// TreeLevel Tools — the binary event file of TreeLevel (.tlev).
//
// The structure of HepMC — particles, vertices, attributes — with the numbers in double precision as the generator
// holds them, laid out in columns by blocks of events, each block compressed with raw deflate (RFC 1951). About five
// times smaller than HepMC text and nothing lost. The format is described in Protocol/TLEV.md; TreeLevel reads it
// with FeynCore's TreeLevelEvents.swift, and the two must agree byte for byte.
//
// Used by the Pythia driver (written directly, event by event) and by the engine (the text of Herwig, Sherpa,
// WHIZARD and of its own Les Houches passthrough, converted at the end of the run).
//
// Deflate comes from zlib when the build defines TREELEVEL_ZLIB (and links -lz, or -sUSE_ZLIB=1 under Emscripten).
// Without it the blocks are stored as they are — three times smaller than text rather than five, and read the same.
//
// Copyright (C) 2026 Guglielmo Pasa. GNU General Public License v3 or later.

#pragma once

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>
#ifdef TREELEVEL_ZLIB
#include <zlib.h>
#endif

namespace tlev {

inline const char kMagic[4] = {'T', 'L', 'E', 'V'};
constexpr uint16_t kVersion = 1;
constexpr size_t kRecordHeader = 20;

/// Is the file a .tlev? (The name says nothing: an older engine writes text under the same name.)
inline bool isBinary(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  char b[4] = {};
  return in.read(b, 4) && std::memcmp(b, kMagic, 4) == 0;
}

/// A vertex: the ids (1-based) of the particles that enter it, and where it is when it is placed.
struct Vertex {
  std::vector<int32_t> incoming;
  bool placed = false;
  double x = 0, y = 0, z = 0, t = 0;
};

/// One event as it is stored: particles 1…n, vertices −1, −2, … in order. `parent` is a vertex (< 0), a particle
/// (> 0) or nothing (0) — HepMC's production vertex, or its shortcut to a single mother.
struct Event {
  double weight = 1;
  int32_t processCode = 0;
  std::string processName;
  bool mev = false, cm = false, hasCrossSection = false;
  double crossSection = 0, crossSectionError = 0;
  std::vector<int32_t> parent, pdg, status, flow1, flow2, generatorStatus;
  std::vector<double> px, py, pz, e, m;
  std::vector<Vertex> vertices;
  struct Own { int32_t particle; double x, y, z, t; };
  std::vector<Own> own;   // where a particle is born when it is not the position of its vertex

  size_t size() const { return pdg.size(); }
  /// Adds a particle and returns its id (1-based).
  int32_t add(int32_t parentId, int32_t id, int32_t st, double px_, double py_, double pz_, double e_, double m_) {
    parent.push_back(parentId); pdg.push_back(id); status.push_back(st);
    px.push_back(px_); py.push_back(py_); pz.push_back(pz_); e.push_back(e_); m.push_back(m_);
    flow1.push_back(0); flow2.push_back(0); generatorStatus.push_back(0);
    return int32_t(pdg.size());
  }
};

namespace detail {

struct Bytes {
  std::vector<uint8_t> b;
  void u8(uint8_t x) { b.push_back(x); }
  void u16(uint16_t x) { raw(&x, 2); }
  void u32(uint64_t x) { const uint32_t v = uint32_t(x); raw(&v, 4); }
  void i32(int32_t x) { raw(&x, 4); }
  void f64(double x) { raw(&x, 8); }
  void raw(const void* p, size_t n) { const auto* c = static_cast<const uint8_t*>(p); b.insert(b.end(), c, c + n); }
};

inline bool littleEndian() { const uint16_t x = 1; uint8_t c; std::memcpy(&c, &x, 1); return c == 1; }

/// The columns of a block, in the order TLEV.md gives them.
inline std::vector<uint8_t> encode(const std::vector<Event>& events) {
  size_t nP = 0, nV = 0, nI = 0, nO = 0;
  Bytes names;
  for (const auto& ev : events) {
    nP += ev.size(); nV += ev.vertices.size(); nO += ev.own.size();
    for (const auto& v : ev.vertices) nI += v.incoming.size();
    if (!ev.processName.empty()) {
      const size_t n = std::min<size_t>(ev.processName.size(), 65535);
      names.u16(uint16_t(n)); names.raw(ev.processName.data(), n);
    }
  }
  Bytes b;
  b.b.reserve(24 + events.size() * 50 + nP * 76 + nV * 37 + nI * 4 + nO * 36 + names.b.size());
  b.u32(events.size()); b.u32(nP); b.u32(nV); b.u32(nI); b.u32(nO); b.u32(names.b.size());
  for (const auto& ev : events) b.u32(ev.size());
  for (const auto& ev : events) b.u32(ev.vertices.size());
  for (const auto& ev : events) b.u32(ev.own.size());
  for (const auto& ev : events) b.f64(ev.weight);
  for (const auto& ev : events) b.i32(ev.processCode);
  for (const auto& ev : events)
    b.u8(uint8_t((ev.mev ? 1 : 0) | (ev.cm ? 2 : 0) | (ev.processName.empty() ? 0 : 4) | (ev.hasCrossSection ? 8 : 0)));
  for (const auto& ev : events) b.f64(ev.hasCrossSection ? ev.crossSection : 0);
  for (const auto& ev : events) b.f64(ev.hasCrossSection ? ev.crossSectionError : 0);
  b.raw(names.b.data(), names.b.size());
  auto ints = [&](std::vector<int32_t> Event::*column) { for (const auto& ev : events) b.raw((ev.*column).data(), 4 * ev.size()); };
  auto reals = [&](std::vector<double> Event::*column) { for (const auto& ev : events) b.raw((ev.*column).data(), 8 * ev.size()); };
  ints(&Event::parent); ints(&Event::pdg); ints(&Event::status);
  reals(&Event::px); reals(&Event::py); reals(&Event::pz); reals(&Event::e); reals(&Event::m);
  ints(&Event::flow1); ints(&Event::flow2); ints(&Event::generatorStatus);
  for (const auto& ev : events) for (const auto& v : ev.vertices) b.u32(v.incoming.size());
  for (const auto& ev : events) for (const auto& v : ev.vertices) b.u8(v.placed ? 1 : 0);
  for (int c = 0; c < 4; ++c)
    for (const auto& ev : events)
      for (const auto& v : ev.vertices) b.f64(!v.placed ? 0 : c == 0 ? v.x : c == 1 ? v.y : c == 2 ? v.z : v.t);
  for (const auto& ev : events) for (const auto& v : ev.vertices) b.raw(v.incoming.data(), 4 * v.incoming.size());
  for (const auto& ev : events) for (const auto& o : ev.own) b.u32(uint32_t(o.particle));
  for (int c = 0; c < 4; ++c)
    for (const auto& ev : events)
      for (const auto& o : ev.own) b.f64(c == 0 ? o.x : c == 1 ? o.y : c == 2 ? o.z : o.t);
  return std::move(b.b);
}

/// Raw deflate (no zlib header), or nothing when zlib is not in the build.
inline bool deflate(const std::vector<uint8_t>& in, std::vector<uint8_t>& out) {
#ifdef TREELEVEL_ZLIB
  z_stream z{};
  if (deflateInit2(&z, 6, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY) != Z_OK) return false;
  out.resize(deflateBound(&z, uLong(in.size())));
  z.next_in = const_cast<Bytef*>(in.data()); z.avail_in = uInt(in.size());
  z.next_out = out.data(); z.avail_out = uInt(out.size());
  const int r = ::deflate(&z, Z_FINISH);
  out.resize(z.total_out);
  deflateEnd(&z);
  return r == Z_STREAM_END;
#else
  (void)in; (void)out;
  return false;
#endif
}

}  // namespace detail

/// Writes a .tlev block by block: never more than one block in memory.
class Writer {
public:
  /// A block: 1 000 events or 200 000 particles — at most 13 MB before deflate.
  size_t eventsPerBlock = 1000, particlesPerBlock = 200000;

  explicit Writer(const std::string& path) : out_(path, std::ios::binary | std::ios::trunc) {
    if (!detail::littleEndian()) { out_.setstate(std::ios::failbit); return; }
    detail::Bytes b;
    b.raw(kMagic, 4); b.u16(kVersion); b.u16(0);
    write(b.b);
  }
  ~Writer() { if (!finished_) finish(std::nullopt); }
  bool good() const { return out_.good(); }
  long events() const { return events_; }

  void append(Event&& ev) {
    particles_ += ev.size();
    pending_.push_back(std::move(ev));
    ++events_;
    if (pending_.size() >= eventsPerBlock || particles_ >= particlesPerBlock) flush();
  }

  void runInfo(const std::vector<std::string>& lines) {
    if (lines.empty()) return;
    flush();
    std::string text;
    for (size_t k = 0; k < lines.size(); ++k) text += (k ? "\n" : "") + lines[k];
    record('R', std::vector<uint8_t>(text.begin(), text.end()), false, 0, 0);
  }

  /// The last block, the final cross section (pb) when there is one, the end mark.
  void finish(std::optional<std::pair<double, double>> crossSection) {
    if (finished_) return;
    finished_ = true;
    flush();
    if (crossSection) {
      detail::Bytes b; b.f64(crossSection->first); b.f64(crossSection->second);
      record('S', b.b, false, 0, 0);
    }
    record('E', {}, false, 0, 0);
    out_.flush();
  }

private:
  std::ofstream out_;
  std::vector<Event> pending_;
  size_t particles_ = 0;
  long events_ = 0;
  bool finished_ = false;

  void write(const std::vector<uint8_t>& b) { out_.write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size())); }

  void flush() {
    if (pending_.empty()) return;
    record('B', detail::encode(pending_), true, pending_.size(), particles_);
    pending_.clear();
    particles_ = 0;
  }

  void record(char kind, const std::vector<uint8_t>& payload, bool compress, size_t events, size_t particles) {
    std::vector<uint8_t> packed;
    const bool deflated = compress && !payload.empty() && detail::deflate(payload, packed);
    const std::vector<uint8_t>& stored = deflated ? packed : payload;
    detail::Bytes h;
    h.u8(uint8_t(kind)); h.u8(deflated ? 1 : 0); h.u16(0);
    h.u32(payload.size()); h.u32(stored.size()); h.u32(events); h.u32(particles);
    write(h.b);
    write(stored);
  }
};

/// Events and the cross section a .tlev carries, from its record headers alone (nothing is inflated).
struct Summary { long events = 0; long particles = 0; bool complete = false; std::optional<std::pair<double, double>> crossSection; };

inline Summary summary(const std::string& path) {
  Summary s;
  std::ifstream in(path, std::ios::binary);
  char head[8];
  if (!in.read(head, 8) || std::memcmp(head, kMagic, 4) != 0) return s;
  uint8_t h[kRecordHeader];
  while (in.read(reinterpret_cast<char*>(h), kRecordHeader)) {
    uint32_t stored, events, particles;
    std::memcpy(&stored, h + 8, 4); std::memcpy(&events, h + 12, 4); std::memcpy(&particles, h + 16, 4);
    if (h[0] == 'E') { s.complete = true; break; }
    if (h[0] == 'S' && stored == 16) {
      double v[2];
      if (!in.read(reinterpret_cast<char*>(v), 16)) break;
      s.crossSection = std::make_pair(v[0], v[1]);
      continue;
    }
    s.events += events; s.particles += particles;
    in.seekg(stored, std::ios::cur);
  }
  return s;
}

// ---------------------------------------------------------------------------------------------------------------
// HepMC text (Asciiv3 of HepMC3, or IO_GenEvent of HepMC2) → .tlev, read line by line. The same reading as
// HepMC3.parse in FeynCore, so that the file read back is the one the text would have given.

namespace detail {

struct RawEvent {
  std::vector<long> ids;                                   // HepMC id of each particle, in order
  std::unordered_map<long, int32_t> index;                 // HepMC id → position
  Event plain;                                             // particles already in order; parents etc. resolved at the end
  std::map<long, std::vector<long>> vertexIncoming;
  std::unordered_map<long, long> particleVertex;
  std::map<long, std::array<double, 4>> vertexPosition;   // x y z t
  std::unordered_map<long, std::array<int32_t, 3>> attributes;   // flow1 flow2 pythia_status
  std::unordered_map<long, std::array<double, 4>> own;
  long vertex = 0;                                         // HepMC2: the vertex whose outgoing particles follow
};

inline std::string upper(std::string s) { for (char& c : s) if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A'); return s; }
inline bool toLong(const std::string& s, long& v) {
  if (s.empty()) return false;
  char* end = nullptr;
  v = std::strtol(s.c_str(), &end, 10);
  return end && *end == 0;
}
inline bool toDouble(const std::string& s, double& v) {
  if (s.empty()) return false;
  char* end = nullptr;
  v = std::strtod(s.c_str(), &end);
  return end && *end == 0;
}

/// Numbers HepMC wrote, in the order .tlev stores them (as FeynCore's TreeLevelEvents.encode does).
inline Event resolve(RawEvent&& r) {
  Event ev = std::move(r.plain);
  const size_t n = ev.size();
  std::vector<long> idOf(n, 0);
  for (const auto& [id, k] : r.index) if (size_t(k) < n) idOf[k] = id;
  std::set<long> vertexIds;
  for (const auto& kv : r.vertexIncoming) vertexIds.insert(kv.first);
  for (const auto& kv : r.vertexPosition) vertexIds.insert(kv.first);
  for (const auto& kv : r.particleVertex) if (kv.second < 0) vertexIds.insert(kv.second);
  std::map<long, int32_t> vmap;
  int32_t j = 0;
  for (auto it = vertexIds.rbegin(); it != vertexIds.rend(); ++it) vmap[*it] = -(++j);
  for (size_t k = 0; k < n; ++k) {
    const long id = idOf[k];
    int32_t parent = 0;
    if (auto f = r.particleVertex.find(id); f != r.particleVertex.end()) {
      if (f->second < 0) { auto v = vmap.find(f->second); parent = v == vmap.end() ? 0 : v->second; }
      else if (auto m = r.index.find(f->second); m != r.index.end()) parent = m->second + 1;
    }
    ev.parent[k] = parent;
    if (auto a = r.attributes.find(id); a != r.attributes.end()) {
      ev.flow1[k] = a->second[0]; ev.flow2[k] = a->second[1]; ev.generatorStatus[k] = a->second[2];
    }
    if (auto o = r.own.find(id); o != r.own.end())
      ev.own.push_back({int32_t(k + 1), o->second[0], o->second[1], o->second[2], o->second[3]});
  }
  for (auto it = vertexIds.rbegin(); it != vertexIds.rend(); ++it) {
    Vertex v;
    if (auto f = r.vertexIncoming.find(*it); f != r.vertexIncoming.end())
      for (long id : f->second) if (auto m = r.index.find(id); m != r.index.end()) v.incoming.push_back(m->second + 1);
    if (auto p = r.vertexPosition.find(*it); p != r.vertexPosition.end()) {
      v.placed = true; v.x = p->second[0]; v.y = p->second[1]; v.z = p->second[2]; v.t = p->second[3];
    }
    ev.vertices.push_back(std::move(v));
  }
  return ev;
}

}  // namespace detail

/// Rewrites a HepMC text file as .tlev. Returns the number of events, or −1 when the files cannot be opened.
inline long convert(const std::string& textPath, const std::string& tlevPath) {
  std::ifstream in(textPath, std::ios::binary);
  if (!in) return -1;
  Writer w(tlevPath);
  if (!w.good()) return -1;
  std::optional<detail::RawEvent> current;
  std::optional<std::pair<double, double>> crossSection;
  std::vector<std::string> runInfo;
  bool hepmc2 = false;
  auto flush = [&]() { if (current) { w.append(detail::resolve(std::move(*current))); current.reset(); } };
  std::string raw;
  std::vector<std::string> f;
  while (std::getline(in, raw)) {
    const size_t a = raw.find_first_not_of(" \t\r");
    if (a == std::string::npos) continue;
    const size_t b = raw.find_last_not_of(" \t\r");
    const std::string line = raw.substr(a, b - a + 1);
    if (line.rfind("HepMC::", 0) == 0) {
      if (line.find("IO_GenEvent") != std::string::npos) hepmc2 = true;
      if (line.find("Asciiv3") != std::string::npos) hepmc2 = false;
      continue;
    }
    f.clear();
    { std::istringstream s(line); std::string t; while (s >> t) f.push_back(t); }
    long l = 0, id = 0;
    double x = 0;
    switch (line[0]) {
    case 'E':
      flush();
      current.emplace();
      if (hepmc2 && f.size() >= 7 && detail::toLong(f[6], l) && l > 0) current->plain.processCode = int32_t(l);
      break;
    case 'U':
      if (!current) break;
      if (f.size() >= 2 && detail::upper(f[1]) == "MEV") current->plain.mev = true;
      if (f.size() >= 3 && detail::upper(f[2]) == "CM") current->plain.cm = true;
      break;
    case 'W':
      if (current && f.size() >= 2 && detail::toDouble(f[1], x)) current->plain.weight = x;
      break;
    case 'A': {
      double xs, err;
      if (f.size() >= 5 && f[1] == "0" && f[2] == "GenCrossSection" && detail::toDouble(f[3], xs) && detail::toDouble(f[4], err)) {
        crossSection = std::make_pair(xs, err);
        if (current) { current->plain.hasCrossSection = true; current->plain.crossSection = xs; current->plain.crossSectionError = err; }
      }
      if (!current) break;
      std::array<double, 4> at;
      if (f.size() >= 7 && detail::toLong(f[1], id) && id > 0 && f[2] == "production" && detail::toDouble(f[3], at[0])
          && detail::toDouble(f[4], at[1]) && detail::toDouble(f[5], at[2]) && detail::toDouble(f[6], at[3]))
        current->own[id] = at;
      if (f.size() >= 4 && detail::toLong(f[1], id) && id > 0 && detail::toLong(f[3], l)) {
        const int slot = f[2] == "flow1" ? 0 : f[2] == "flow2" ? 1 : f[2] == "pythia_status" ? 2 : -1;
        if (slot >= 0) {
          auto& att = current->attributes.try_emplace(id, std::array<int32_t, 3>{0, 0, 0}).first->second;
          att[slot] = int32_t(l);
        }
      }
      if (f.size() >= 4 && f[1] == "0" && f[2] == "signal_process_id" && detail::toLong(f[3], l)) current->plain.processCode = int32_t(l);
      if (f.size() >= 4 && f[1] == "0" && f[2] == "signal_process_name") {
        const size_t at2 = line.find("signal_process_name") + std::strlen("signal_process_name");
        const size_t s = line.find_first_not_of(" \t", at2);
        current->plain.processName = s == std::string::npos ? "" : line.substr(s);
      }
      break;
    }
    case 'V': {
      if (!current || f.size() < 3 || !detail::toLong(f[1], id)) break;
      auto& r = *current;
      if (hepmc2) {
        r.vertex = id;
        std::array<double, 4> p;
        if (f.size() >= 7 && detail::toDouble(f[3], p[0]) && detail::toDouble(f[4], p[1]) && detail::toDouble(f[5], p[2])
            && detail::toDouble(f[6], p[3]) && (p[0] != 0 || p[1] != 0 || p[2] != 0 || p[3] != 0))
          r.vertexPosition[id] = p;
      } else {
        const size_t open = line.find('['), close = line.find(']');
        if (open == std::string::npos || close == std::string::npos || close < open) break;
        std::vector<long> in;
        std::string inside = line.substr(open + 1, close - open - 1), item;
        std::istringstream s(inside);
        while (std::getline(s, item, ',')) {
          const size_t i0 = item.find_first_not_of(" \t"), i1 = item.find_last_not_of(" \t");
          long v;
          if (i0 != std::string::npos && detail::toLong(item.substr(i0, i1 - i0 + 1), v)) in.push_back(v);
        }
        r.vertexIncoming[id] = std::move(in);
        const size_t at = line.find('@');
        if (at != std::string::npos) {
          std::istringstream s2(line.substr(at + 1));
          std::vector<double> n;
          std::string t;
          while (s2 >> t) { double v; if (detail::toDouble(t, v)) n.push_back(v); }
          if (n.size() >= 4) r.vertexPosition[id] = {n[0], n[1], n[2], n[3]};
        }
      }
      break;
    }
    case 'P': {
      if (!current) break;
      auto& r = *current;
      long pdg, st, parent = 0;
      double q[5];
      if (hepmc2) {
        if (f.size() < 9 || !detail::toLong(f[1], id) || !detail::toLong(f[2], pdg)) break;
        bool ok = true;
        for (int c = 0; c < 5; ++c) ok = ok && detail::toDouble(f[3 + c], q[c]);
        if (!ok || !detail::toLong(f[8], st)) break;
        if (r.vertex != 0) r.particleVertex[id] = r.vertex;
        long end;
        if (f.size() >= 12 && detail::toLong(f[11], end) && end != 0) r.vertexIncoming[end].push_back(id);
      } else {
        if (f.size() < 10 || !detail::toLong(f[1], id) || !detail::toLong(f[2], parent) || !detail::toLong(f[3], pdg)) break;
        bool ok = true;
        for (int c = 0; c < 5; ++c) ok = ok && detail::toDouble(f[4 + c], q[c]);
        if (!ok || !detail::toLong(f[9], st)) break;
        if (parent != 0) r.particleVertex[id] = parent;
      }
      r.index[id] = int32_t(r.plain.size());
      r.ids.push_back(id);
      r.plain.add(0, int32_t(pdg), int32_t(st), q[0], q[1], q[2], q[3], q[4]);
      break;
    }
    case 'T': case 'N': case 'C': case 'F': case 'H': {
      double xs, err;
      if (hepmc2 && line[0] == 'C' && f.size() >= 3 && detail::toDouble(f[1], xs) && detail::toDouble(f[2], err))
        crossSection = std::make_pair(xs, err);
      if (line[0] == 'N' || line[0] == 'T' || line[0] == 'C') runInfo.push_back(line);
      break;
    }
    default:
      break;
    }
  }
  flush();
  w.runInfo(runInfo);
  w.finish(crossSection);
  return w.good() ? w.events() : -1;
}

}  // namespace tlev
