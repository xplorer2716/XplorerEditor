// Measurement of the transmit queue: real XpanderController, simulated synthesizer output.
#include "xplorer/controller/XpanderController.hpp"
#include "xplorer/settings/SettingsService.hpp"
#define NOMINMAX
#include <windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <map>
#include <mutex>
#include <thread>
using namespace std::chrono;
using Clock = steady_clock;
using xplorer::controller::XpanderController;
struct Sent { double t; std::vector<std::uint8_t> b; };
struct Recorder { std::mutex m; std::vector<Sent> sent; Clock::time_point t0 = Clock::now();
  double now() const { return duration<double, std::milli>(Clock::now() - t0).count(); } };
struct Out final : common::midi::MidiOutputPort { Recorder& r; explicit Out(Recorder& x) : r(x) {}
  std::string deviceName() const override { return "out"; }
  void send(const common::midi::MidiMessage& m) override { const auto s = m.bytes(); std::lock_guard l(r.m); r.sent.push_back({r.now(), {s.begin(), s.end()}}); } };
struct Backend final : common::midi::MidiBackend { Recorder r;
  std::vector<std::string> inputDeviceNames() const override { return {}; }
  std::vector<std::string> outputDeviceNames() const override { return {"out"}; }
  std::unique_ptr<common::midi::MidiInputPort> openInput(const std::string&) override { return nullptr; }
  std::unique_ptr<common::midi::MidiOutputPort> openOutput(const std::string&) override { return std::make_unique<Out>(r); } };

enum class Mode { Fifo, NewestByPage, Mailbox };
const char* label(Mode m) { return m == Mode::Fifo ? "queue today" : m == Mode::NewestByPage ? "first proposal" : "queue + mailbox"; }

struct Bench final : XpanderController {
  Mode mode; std::mutex boxM; std::vector<std::string> names; std::vector<int> box; std::vector<bool> flag; std::size_t next = 0;
  Bench(Backend& b, xplorer::settings::ISettingsService& s, Mode m) : XpanderController(b, s), mode(m) {}
  void host(std::size_t i, int v) { if (mode != Mode::Mailbox) { setParameter(names[i], v); return; }
    std::lock_guard l(boxM); if (box[i] != v) { box[i] = v; flag[i] = true; } }
  void pull() { std::string n; int v = 0; { std::lock_guard l(boxM);
      for (std::size_t k = 0; k < names.size(); ++k) { const auto i = (next + k) % names.size(); if (flag[i]) { flag[i] = false; n = names[i]; v = box[i]; next = i + 1; break; } } }
    if (!n.empty()) setParameter(n, v); }
  std::size_t pending() { std::lock_guard l(_queueMutex); return _parameterQueue.size(); }
  // First proposal: one waiting value per name, those of the current page first
  void regroup() { std::lock_guard l(_queueMutex); std::deque<std::unique_ptr<midiapp::model::AbstractParameter>> out;
    for (auto& p : _parameterQueue) { auto it = std::find_if(out.begin(), out.end(), [&](auto& q) { return q->name() == p->name(); });
      if (it != out.end()) *it = std::move(p); else out.push_back(std::move(p)); }
    int pg = 0, sp = 0; _pageSubPageHelper.getPageSubPage(pg, sp);
    std::stable_partition(out.begin(), out.end(), [&](auto& q) { auto* x = dynamic_cast<xplorer::model::XpanderParameter*>(q.get()); return x && x->page() == pg && x->subPage() == sp; });
    _parameterQueue = std::move(out); }
  // Copy of XpanderController::workerThreadProc, with the marked additions
  void workerThreadProc(std::stop_token st) override {
    while (waitForTransmitDelay(st)) {
      scanChangedParametersIntoQueue();
      if (mode == Mode::Mailbox && pending() == 0) { pull(); scanChangedParametersIntoQueue(); } // addition
      if (mode == Mode::NewestByPage) regroup();                                                  // addition
      std::unique_ptr<midiapp::model::AbstractParameter> p;
      if (!dequeueParameter(p) || !verifySynthOutputDevice()) continue;
      const auto* x = dynamic_cast<const xplorer::model::XpanderParameter*>(p.get());
      int pg = 0, sp = 0; _pageSubPageHelper.getPageSubPage(pg, sp);
      if (x && (pg != x->page() || sp != x->subPage())) {
        sendDataToSynthOutputDevice(x->pageSelectMessage()); _pageSubPageHelper.updatePageSubPage(x->page(), x->subPage());
        if (!waitForTransmitDelay(st)) break; }
      sendDataToSynthOutputDevice(p->message()); } }
};
using Key = std::tuple<int, int, int>;
struct Rig { Backend b; xplorer::settings::InMemorySettingsService s; Bench c;
  Rig(Mode m, int delay) : c(b, s, m) { auto x = s.allUsersSettings(); x.midiConfig.smartAllNotesOff = false; s.saveSettings(x);
    c.setParameterTransmitDelay(delay); c.setSynthOutputDevice("out"); c.start(); std::this_thread::sleep_for(300ms); std::lock_guard l(b.r.m); b.r.sent.clear(); }
  ~Rig() { c.stop(); } };

void automation(Mode mode, int delay, std::vector<std::string> names, double seconds) {
  Rig rig(mode, delay); auto& c = rig.c; c.names = names; c.box.assign(names.size(), -999); c.flag.assign(names.size(), false);
  std::map<Key, std::size_t> ids; for (std::size_t i = 0; i < names.size(); ++i) { auto* p = dynamic_cast<xplorer::model::XpanderParameter*>(c.getParameter(names[i]));
    const auto msg = p->message(); ids[{p->page(), p->subPage(), msg.bytes()[5]}] = i; }
  std::vector<std::vector<std::pair<double, int>>> hist(names.size());
  const double start = rig.b.r.now(); int step = 0;
  while (rig.b.r.now() - start < seconds * 1000) { // a curve per parameter, one block of the host every 10 ms
    for (std::size_t i = 0; i < names.size(); ++i) { const int ph = (step / 2 + static_cast<int>(i) * 7) % 124; const int v = ph < 62 ? ph : 124 - ph; hist[i].push_back({rig.b.r.now(), v}); c.host(i, v); }
    ++step; std::this_thread::sleep_for(10ms); }
  const double end = rig.b.r.now(); const auto left = c.pending();
  std::size_t last = 0; for (;;) { std::this_thread::sleep_for(milliseconds(delay * 6 + 100)); std::lock_guard l(rig.b.r.m); if (rig.b.r.sent.size() == last) break; last = rig.b.r.sent.size(); }
  int pg = -1, sp = -1; double late = 0, gap = 0, minGap = 1e9; std::vector<double> prev(names.size(), start); std::vector<int> fin(names.size(), -1); int pages = 0, values = 0; double prevT = -1, lastT = end;
  { int p0 = 0, s0 = 0; (void)p0; (void)s0; }
  pg = static_cast<int>(xplorer::model::EnumPages::VCO_1_X); sp = 0;
  for (auto& m : rig.b.r.sent) { if (prevT >= 0) minGap = std::min(minGap, m.t - prevT); prevT = m.t; lastT = m.t;
    if (m.b[3] == 0x0B) { pg = m.b[4]; sp = m.b[5]; ++pages; continue; } if (m.b[3] != 0x0A) continue;
    auto it = ids.find({pg, sp, m.b[5]}); if (it == ids.end()) { std::printf("?? unknown frame\n"); continue; } const auto i = it->second; ++values; const int v = m.b[9]; fin[i] = v;
    double age = 1e9; for (auto h = hist[i].rbegin(); h != hist[i].rend(); ++h) if (h->first <= m.t && h->second == v) { // the value held until the next change
        const double until = h == hist[i].rbegin() ? m.t : std::prev(h)->first; age = std::max(0.0, m.t - until); break; }
    late = std::max(late, age); if (m.t < end) { gap = std::max(gap, m.t - prev[i]); prev[i] = m.t; } }
  bool same = true; for (std::size_t i = 0; i < names.size(); ++i) same = same && fin[i] == hist[i].back().second;
  std::printf("%-16s %3d ms  %zu par.  waiting at end %5zu  sends for %7.1f s after the end  oldest value %8.0f ms  longest gap %6.0f ms  pages %4d values %4d  min interval %5.1f ms  final values %s\n",
    label(mode), delay, names.size(), left, std::max(0.0, lastT - end) / 1000, late, gap, pages, values, minGap, same ? "right" : "WRONG"); std::fflush(stdout); }

void matrix(Mode mode) { // two sources added to one destination, by the user, in one gesture each
  Rig rig(mode, 20); rig.c.changeModulationSource(1, -20, 0, 0, 1); rig.c.changeModulationSource(2, 30, 1, 0, 2); std::this_thread::sleep_for(700ms);
  std::lock_guard l(rig.b.r.m); std::printf("%-16s %zu messages:", label(mode), rig.b.r.sent.size());
  for (auto& m : rig.b.r.sent) if (m.b[3] == 0x0F) std::printf(" [id %d cmd %d val %d]", m.b[5], m.b[7], m.b[9]); else std::printf(" [page %d/%d]", m.b[4], m.b[5]); std::printf("\n"); }

void matrixDuring(Mode mode, int delay, std::vector<std::string> names, double seconds) { // one source added by the user after some seconds of automation
  Rig rig(mode, delay); auto& c = rig.c; c.names = names; c.box.assign(names.size(), -999); c.flag.assign(names.size(), false);
  const double start = rig.b.r.now(); double asked = 0; int step = 0;
  while (rig.b.r.now() - start < seconds * 1000) { for (std::size_t i = 0; i < names.size(); ++i) { const int ph = (step / 2 + static_cast<int>(i) * 7) % 124; c.host(i, ph < 62 ? ph : 124 - ph); }
    ++step; std::this_thread::sleep_for(10ms); }
  asked = rig.b.r.now(); c.changeModulationSource(1, -20, 0, 0, 1);
  for (int k = 0; k < 3000; ++k) { std::this_thread::sleep_for(50ms); std::lock_guard l(rig.b.r.m); int n = 0; double last = 0; std::string order;
    for (auto& m : rig.b.r.sent) if (m.b[3] == 0x0F) { ++n; last = m.t; order += " " + std::to_string(m.b[7]); }
    if (n == 4) { std::printf("%-16s %3d ms  user adds a source after %.0f s of automation: complete %7.1f s later, commands in order%s\n", label(mode), delay, seconds, (last - asked) / 1000, order.c_str()); std::fflush(stdout); return; } }
  std::printf("%-16s never complete\n", label(mode)); }

int main(int argc, char** argv) { timeBeginPeriod(1); const double s = argc > 1 ? std::atof(argv[1]) : 10;
  std::printf("--- matrix commands\n"); for (auto m : {Mode::Fifo, Mode::NewestByPage, Mode::Mailbox}) matrix(m);
  std::printf("--- automation for %.0f s\n", s);
  const std::vector<std::string> one{"VCF_FREQ"}, two{"VCF_FREQ", "VCF_RES"}, eight{"VCO1_FREQ", "VCO1_PW", "VCF_FREQ", "VCF_RES", "ENV_1_ATTACK", "ENV_1_DECAY", "LFO_1_SPEED", "LFO_1_AMP"};
  for (int d : {20, 100}) for (auto m : {Mode::Fifo, Mode::Mailbox}) matrixDuring(m, d, eight, s);
  for (int d : {20, 100}) for (auto& n : {one, two, eight}) for (auto m : {Mode::Fifo, Mode::Mailbox}) automation(m, d, n, s); }
