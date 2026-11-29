// Replays a public ESP32 CSI recording (Wallhack1.8k, Strohmayer & Kampel) through the REAL firmware code
// (firmware/WiRadar_C6/csi_core.h + csi_math.h, built on the PC with tests/stubs) and reports how well it separates
// "no presence" from "walking" / "walking + arm-waving".
//
//   g++ -O2 -std=c++17 -Itests/stubs -Ifirmware/WiRadar_C6 -o /tmp/eval_dataset tests/eval_dataset.cpp
//   /tmp/eval_dataset <dir containing LOS/ and NLOS/>      (scripts/eval_dataset.sh downloads the data and runs this)
//
// Protocol per scenario/antenna system (LOS or NLOS, BQ or PIFA):
//   1. b1.csv (empty): normal 5 s calibration -> floor; the rest of the file gives the false-alarm rate.
//   2. w*.csv / ww*.csv: fresh baseline, SAME floor, first 10 s discarded; detected-time fraction and ratio distribution.
// Labels are per file (whole file = that class), so "recall" here is the share of time flagged, not per-event.
#include <cstdio>
#include <string>
#include <vector>
#include "Arduino.h"
#include "csi_core.h"

uint32_t g_now_ms = 0;
SerialStub Serial;

struct Pkt { uint32_t t_ms; int len; int8_t buf[CSI_NSUB * 2]; };

static bool loadCsv(const std::string &path, std::vector<Pkt> &out) {
  FILE *f = fopen(path.c_str(), "r");
  if (!f) return false;
  std::string line; line.reserve(8192);
  char chunk[65536];
  bool header = true; bool havePrev = false; uint32_t prevTs = 0; uint32_t t = 0;
  while (fgets(chunk, sizeof(chunk), f)) {
    line.assign(chunk);
    if (header) { header = false; continue; }
    size_t q = line.find("\"[");
    if (q == std::string::npos) continue;
    // fields before the quoted data: type,id,mac,rssi,rate,sig_mode,mcs,bandwidth,smoothing,not_sounding,aggregation,
    // stbc,fec_coding,sgi,noise_floor,ampdu_cnt,channel,secondary_channel,local_timestamp(18),ant,sig_len,rx_state,len(22),first_word
    std::vector<std::string> f0; size_t s = 0;
    while (s < q) { size_t c = line.find(',', s); if (c == std::string::npos || c > q) break; f0.push_back(line.substr(s, c - s)); s = c + 1; }
    if (f0.size() < 24) continue;
    uint32_t ts = (uint32_t)strtoul(f0[18].c_str(), nullptr, 10);
    int len = atoi(f0[22].c_str());
    if (len <= 0 || len > CSI_NSUB * 2) continue;
    Pkt p; p.len = len;
    const char *c = line.c_str() + q + 2; int n = 0;
    while (*c && *c != ']' && n < len) { char *e; long v = strtol(c, &e, 10); if (e == c) break; p.buf[n++] = (int8_t)v; c = e; if (*c == ',') c++; }
    if (n != len) continue;
    if (havePrev) { uint32_t dus = ts - prevTs; uint32_t dms = dus / 1000; t += (dus == 0 || dms > 500) ? 10 : (dms ? dms : 1); }
    prevTs = ts; havePrev = true; p.t_ms = t;
    out.push_back(p);
  }
  fclose(f);
  return !out.empty();
}

static const uint8_t MAC[6] = {0x1a, 0, 0, 0, 0, 0};

struct Stats { double dur_s = 0; size_t pkts = 0; double detected_s = 0; int events = 0; std::vector<float> ratios; float floor = 0; };

// preset_floor < 0: normal calibration (stats start when it ends); otherwise skip calibration with that floor.
static Stats run(const std::vector<Pkt> &pk, float preset_floor, uint32_t warm_ms) {
  s_motion = 0; s_pkts = 0; s_lastPktMs = 0; s_fmtHE = s_fmtHT = s_fmtLEG = 0; g_now_ms = 1000;
  setCsiSource(MAC);                                     // starts a calibration (and asks csi_cb to clear the baselines)
  if (preset_floor >= 0) { calibrating = false; floorMotion = calFloor = preset_floor; quietSince = 0; lastAdapt = g_now_ms; }
  Stats st; bool prevDet = false; uint32_t base = g_now_ms, startStats = 0; bool counting = false;
  uint32_t lastT = g_now_ms;
  for (const Pkt &p : pk) {
    uint32_t tp = base + p.t_ms;
    for (uint32_t t = lastT + 2; t < tp; t += 2) { g_now_ms = t; updateMotionState(t); }    // the firmware's loop() runs every ~2 ms
    g_now_ms = tp;
    wifi_csi_info_t info; memset(&info, 0, sizeof(info));
    memcpy(info.mac, MAC, 6); info.buf = (int8_t *)p.buf; info.len = p.len; info.rx_ctrl.cur_bb_format = 2; info.rx_ctrl.rssi = -50;
    csi_cb(nullptr, &info);
    updateMotionState(tp);
    if (!counting && !calibrating && tp - base >= warm_ms) { counting = true; startStats = tp; st.floor = floorMotion; prevDet = detected; }
    if (counting) {
      st.ratios.push_back((float)s_motion / floorMotion);
      if (detected && !prevDet) st.events++;
      if (detected) st.detected_s += (tp - lastT) / 1000.0;
      prevDet = detected;
      st.dur_s = (tp - startStats) / 1000.0; st.pkts++;
    }
    lastT = tp;
  }
  return st;
}

static float pct(std::vector<float> v, float q) { if (v.empty()) return 0; std::sort(v.begin(), v.end()); return v[(size_t)(q * (v.size() - 1))]; }

// P(random walking sample has a higher ratio than a random empty sample): 0.5 = no separation, 1.0 = perfect.
static double auc(const std::vector<float> &neg, const std::vector<float> &pos) {
  std::vector<std::pair<float, int>> all; all.reserve(neg.size() + pos.size());
  for (float v : neg) all.push_back({v, 0});
  for (float v : pos) all.push_back({v, 1});
  std::sort(all.begin(), all.end());
  double rankSum = 0; size_t i = 0;
  while (i < all.size()) { size_t j = i; while (j < all.size() && all[j].first == all[i].first) j++; double avg = (i + 1 + j) / 2.0; for (size_t k = i; k < j; k++) if (all[k].second) rankSum += avg; i = j; }
  double n1 = pos.size(), n0 = neg.size();
  return (rankSum - n1 * (n1 + 1) / 2.0) / (n0 * n1);
}

int main(int argc, char **argv) {
  if (argc < 2) { std::printf("usage: %s <dataset dir with LOS/ and NLOS/>\n", argv[0]); return 2; }
  std::string root = argv[1];
  std::printf("| Scenario | Empty: floor | Empty: false-alarm time | Empty: false events/h | Walking: detected time | Walking+arm-wave: detected time | AUC walking | AUC walking+arm |\n|---|---|---|---|---|---|---|---|\n");
  std::string sweep = "\nThreshold sweep on the smoothed ratio (no hysteresis/hold): false-alarm % of empty samples / walking samples above it\n\n| Scenario | 1.3 | 1.4 | 1.5 | 1.6 | 1.8 (firmware) |\n|---|---|---|---|---|---|\n";
  for (const char *scn : {"LOS", "NLOS"}) for (const char *sys : {"BQ", "PIFA"}) {
    std::string dir = root + "/" + scn + "/" + sys + "/";
    std::vector<Pkt> b; if (!loadCsv(dir + "b1.csv", b)) { std::printf("| %s %s | (b1.csv not found) |\n", scn, sys); continue; }
    Stats e = run(b, -1.0f, 0);
    double fa = e.dur_s > 0 ? 100.0 * e.detected_s / e.dur_s : 0, evh = e.dur_s > 0 ? e.events * 3600.0 / e.dur_s : 0;
    Stats agg[2]; std::vector<float> rr[2];
    for (int cls = 0; cls < 2; cls++) for (int i = 1; i <= 5; i++) {
      std::vector<Pkt> w; if (!loadCsv(dir + (cls ? "ww" : "w") + std::to_string(i) + ".csv", w)) continue;
      Stats s = run(w, e.floor, 10000);
      agg[cls].dur_s += s.dur_s; agg[cls].detected_s += s.detected_s; agg[cls].events += s.events;
      rr[cls].insert(rr[cls].end(), s.ratios.begin(), s.ratios.end());
    }
    std::printf("| %s %s | %.4f | %.1f %% | %.0f | %.1f %% | %.1f %% | %.3f | %.3f |\n", scn, sys, e.floor, fa, evh,
                agg[0].dur_s ? 100.0 * agg[0].detected_s / agg[0].dur_s : 0.0, agg[1].dur_s ? 100.0 * agg[1].detected_s / agg[1].dur_s : 0.0,
                auc(e.ratios, rr[0]), auc(e.ratios, rr[1]));
    {
      char row[256]; int n = snprintf(row, sizeof(row), "| %s %s |", scn, sys);
      std::vector<float> walk = rr[0]; walk.insert(walk.end(), rr[1].begin(), rr[1].end());
      for (float T : {1.3f, 1.4f, 1.5f, 1.6f, 1.8f}) {
        size_t fa2 = 0, tp = 0; for (float v : e.ratios) fa2 += v > T; for (float v : walk) tp += v > T;
        n += snprintf(row + n, sizeof(row) - n, " %.1f / %.1f |", 100.0 * fa2 / std::max<size_t>(1, e.ratios.size()), 100.0 * tp / std::max<size_t>(1, walk.size()));
      }
      sweep += row; sweep += "\n";
    }
    std::printf("<!-- %s %s ratio p50/p90/p99: empty %.2f/%.2f/%.2f  walking %.2f/%.2f/%.2f  walking+arm %.2f/%.2f/%.2f -->\n", scn, sys,
                pct(e.ratios, .5f), pct(e.ratios, .9f), pct(e.ratios, .99f), pct(rr[0], .5f), pct(rr[0], .9f), pct(rr[0], .99f), pct(rr[1], .5f), pct(rr[1], .9f), pct(rr[1], .99f));
  }
  std::printf("%s", sweep.c_str());
  return 0;
}
