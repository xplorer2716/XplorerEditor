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
#include <random>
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
  std::mutex matrixM; // the matrix image has no lock of its own: user edits and automation take turns
  void amount(int row, int v) { std::lock_guard l(matrixM); const auto& e = getModulationEntryByNumber(row); changeModulationSourceAmount(static_cast<int>(e.source), v, static_cast<int>(e.destination), row); }
  std::vector<int> amt = std::vector<int>(21, 0); std::vector<bool> amtF = std::vector<bool>(21, false); int amtNext = 1; bool turn = false;
  void hostAmount(int row, int v) { if (mode != Mode::Mailbox) { amount(row, v); return; } std::lock_guard l(boxM); if (amt[row] != v) { amt[row] = v; amtF[row] = true; } }
  bool pullAmount() { int row = 0, v = 0; { std::lock_guard l(boxM); for (int k = 0; k < 20; ++k) { const int i = (amtNext - 1 + k) % 20 + 1; if (amtF[i]) { amtF[i] = false; row = i; v = amt[i]; amtNext = i % 20 + 1; break; } } }
    if (row) amount(row, v); return row != 0; }
  void pullAny() { turn = !turn; if (!turn || !pullAmount()) pull(); }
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
      if (mode == Mode::Mailbox && pending() == 0) { pullAny(); scanChangedParametersIntoQueue(); } // addition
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


struct Slot { int source = -1, sign = 0, mag = 0, quant = 0; bool operator==(const Slot&) const = default; };
// A simulated Xpander: it numbers the sources of a destination itself and renumbers them after a deletion
struct Synth { std::map<std::pair<int, int>, std::vector<Slot>> m; int page = 0, sub = 0, refused = 0;
  void receive(const std::vector<std::uint8_t>& b) { if (b.size() < 7 || b[0] != 0xF0) return; if (b[3] == 0x0B) { page = b[4]; sub = b[5]; return; } if (b[3] != 0x0F) return;
    auto& v = m[{page, sub}]; const std::size_t id = b[5]; const int cmd = b[7], val = b[9];
    if (cmd == 0) { if (v.size() < 6) v.push_back({val, 0, 0, 0}); else ++refused; return; }
    if (id >= v.size()) { ++refused; return; }
    if (cmd == 1) v.erase(v.begin() + static_cast<long>(id)); else if (cmd == 2) v[id].source = val; else if (cmd == 3) v[id].mag = val; else if (cmd == 5) v[id].quant = val; else if (cmd == 7) v[id].sign = val; } };
void fuzz(Mode mode, unsigned seed, int edits, bool automate, int& bad, int& refused, std::size_t& deepest) {
  using namespace xplorer::model; const int none = static_cast<int>(EnumModulationSourcesModMatrix::NONE);
  Rig rig(mode, 1); auto& c = rig.c; { std::lock_guard l(c.boxM); c.names = {"VCF_FREQ", "VCF_RES", "ENV_1_ATTACK", "LFO_1_SPEED"}; c.box.assign(4, -999); c.flag.assign(4, false); }
  std::atomic<bool> stop{false};
  std::thread host([&] { for (int s = 0; automate && !stop; ++s) { for (std::size_t i = 0; i < 4; ++i) c.host(i, (s + static_cast<int>(i) * 9) % 63); for (int r = 1; r <= 8; ++r) c.hostAmount(r, (s * 3 + r * 11) % 127 - 63); std::this_thread::sleep_for(4ms); } });
  std::mt19937 g(seed); auto pick = [&](int a, int b) { return std::uniform_int_distribution<int>(a, b)(g); };
  for (int k = 0; k < edits; ++k) { { std::lock_guard l(c.matrixM); const int row = pick(1, 20); const auto e = c.getModulationEntryByNumber(row); const int src = static_cast<int>(e.source), dst = static_cast<int>(e.destination);
      const int to = pick(0, 5); // few destinations, so that sources share them
      switch (pick(0, 4)) { case 0: case 1: if (src != none || !c.isMaxSourceCountForDestinationReached(e.destination)) c.changeModulationSource(pick(0, 5) == 0 ? none : pick(0, 20), e.amount(), e.quantize(), dst, row); break;
        case 2: if (to != dst && !c.isMaxSourceCountForDestinationReached(static_cast<EnumModulationDestinations>(to))) c.changeModulationDestination(src, e.amount(), e.quantize(), dst, to, row); break;
        case 3: c.changeModulationSourceAmount(src, pick(-63, 63), dst, row); break; default: c.changeModulationSourceQuantize(src, dst, pick(0, 1), row); } }
    deepest = std::max(deepest, c.pending()); std::this_thread::sleep_for(milliseconds(pick(0, 12))); }
  stop = true; host.join(); std::size_t last = 0; int still = 0; while (still < 4) { std::this_thread::sleep_for(60ms); std::lock_guard l(rig.b.r.m); still = rig.b.r.sent.size() == last ? still + 1 : 0; last = rig.b.r.sent.size(); }
  Synth synth; { std::lock_guard l(rig.b.r.m); for (auto& m : rig.b.r.sent) synth.receive(m.b); }
  std::map<std::pair<int, int>, std::map<int, Slot>> image; for (int row = 1; row <= 20; ++row) { const auto& e = c.getModulationEntryByNumber(row); if (e.idSource == ModulationMatrixEntry::UNDEFINED_ID_SOURCE) continue;
    const auto& p = PAGE_SUBPAGE_FOR_MODULATION_DESTINATION[static_cast<std::size_t>(e.destination)]; image[{static_cast<int>(p.page), p.subPage}][e.idSource] = {static_cast<int>(e.source), e.amount() < 0, std::abs(e.amount()), e.quantize()}; }
  bool same = true; for (auto& [k, v] : synth.m) { std::vector<Slot> w; for (auto& [id, s] : image[k]) { (void)id; w.push_back(s); } same = same && w == v; } for (auto& [k, v] : image) same = same && v.size() == synth.m[k].size();
  bad += !same; refused += synth.refused; }
int main(int, char** v) { timeBeginPeriod(1); const auto m = static_cast<Mode>(std::atoi(v[1])); const bool automate = std::atoi(v[2]) != 0; const unsigned first = static_cast<unsigned>(std::atoi(v[3])), runs = static_cast<unsigned>(std::atoi(v[4])); constexpr int EDITS = 150;
  int bad = 0, refused = 0; std::size_t deepest = 0; for (unsigned s = first; s < first + runs; ++s) fuzz(m, s, EDITS, automate, bad, refused, deepest);
  std::printf("%-16s automation %-3s seeds %2u-%2u, %d edits each: matrix wrong in %2d runs, commands to a missing source %5d, deepest queue %5zu\n", label(m), automate ? "yes" : "no", first, first + runs - 1, EDITS, bad, refused, deepest); }
