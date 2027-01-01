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


// Cutoff from 20 to 60 in one second, one step of the host every 5 ms, alone or with 7 other curves
int main(int, char** v) { timeBeginPeriod(1); const auto mode = static_cast<Mode>(std::atoi(v[1])); const int delay = std::atoi(v[2]); const bool others = std::atoi(v[3]) != 0;
  Rig rig(mode, delay); auto& c = rig.c; { std::lock_guard l(c.boxM); c.names = {"VCF_FREQ"}; if (others) c.names = {"VCF_FREQ", "VCF_RES", "VCO1_FREQ", "VCO1_PW", "ENV_1_ATTACK", "ENV_1_DECAY", "LFO_1_SPEED", "LFO_1_AMP"}; c.box.assign(c.names.size(), -999); c.flag.assign(c.names.size(), false); }
  const auto cut = dynamic_cast<xplorer::model::XpanderParameter*>(c.getParameter("VCF_FREQ")); const double t0 = rig.b.r.now();
  for (double t = 0; t < 1000; t = rig.b.r.now() - t0) { c.host(0, 20 + static_cast<int>(t * 41 / 1000)); for (std::size_t i = 1; i < c.names.size(); ++i) c.host(i, static_cast<int>(t * 60 / 1000)); std::this_thread::sleep_for(5ms); } c.host(0, 60);
  std::size_t last = 0; for (int still = 0; still < 2;) { std::this_thread::sleep_for(milliseconds(delay * 4)); std::lock_guard l(rig.b.r.m); still = rig.b.r.sent.size() == last ? still + 1 : 0; last = rig.b.r.sent.size(); }
  int pg = static_cast<int>(xplorer::model::EnumPages::VCO_1_X), sp = 0, n = 0; double end = 0; std::string s; for (auto& m : rig.b.r.sent) { if (m.b[3] == 0x0B) { pg = m.b[4]; sp = m.b[5]; } else if (m.b[3] == 0x0A && pg == cut->page() && sp == cut->subPage() && m.b[5] == 8) { s += " " + std::to_string(m.b[9]); ++n; end = m.t - t0; } }
  std::printf("%-15s %3d ms, %s: %2d values, last one at %5.2f s:%s\n", label(mode), delay, others ? "8 curves" : "cutoff alone", n, end / 1000, s.c_str()); }
