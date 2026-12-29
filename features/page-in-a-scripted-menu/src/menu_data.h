// The menu pages of the game, BXML files (a tree of names and values, packed or not), read, changed and written again; the same code as in the sister port, whose game has the same engine. Only memory, nothing of Windows and nothing of the runtime:
// tests/menu_data_test.py goes over every page of the player's disc. What does not look exactly as expected is refused, and then the game gets its own file.
//
// BXML, little endian: "BXML", u16 version, u16 flags (1: packed), u32 strings, bytes of the strings, bytes of the values, attributes, nodes, 0. Packed: u32 bytes, zlib. Then the strings (each ends in 0), the values (numbers and colours),
// the attributes of 12 bytes (name, value, u16 count, u16 type; type 1: a string) and the nodes of 32 (name, value, count, type, first child, children, first attribute, attributes). The children of a node lie side by side.
#pragma once
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>
namespace menu_data {
using Bytes = std::vector<uint8_t>; using Unpack = std::function<bool(const uint8_t* from, size_t bytes, uint8_t* to, size_t room)>;
struct Value { uint32_t at = ~0u; uint16_t count = 0, type = 0; std::string text; };      // type 1: text. 0: none. The others: a place in the values, kept as it is
struct Node {
    std::string name; Value value; std::vector<std::pair<std::string, Value>> attributes; std::vector<Node> kids;
    Node() = default;
    Node(std::string n, std::string v = {}, std::vector<std::pair<std::string, std::string>> a = {}, std::vector<Node> k = {}) : name(std::move(n)), kids(std::move(k)) { if (!v.empty()) value = { 0, 0, 1, std::move(v) }; for (auto& [x, y] : a) attributes.push_back({ x, { 0, 0, 1, y } }); }
    Node* child(const char* n, const char* v = nullptr) { for (Node& k : kids) if (k.name == n && (!v || (k.value.type == 1 && k.value.text == v))) return &k; return nullptr; }
    bool named(const char* n) { return child("Name", n) != nullptr; }
    Node* part(const char* n) { for (Node& k : kids) if (k.named(n)) return &k; return nullptr; }      // the child whose Name is n
    Node* holding(const char* kid, const char* v) { for (Node& k : kids) if (k.child(kid, v)) return &k; return nullptr; }
    void replace(const std::string& from, const std::string& to) {
        auto one = [&](Value& v) { if (v.type == 1) for (size_t i = 0; (i = v.text.find(from, i)) != v.text.npos; i += to.size()) v.text.replace(i, from.size(), to); }; one(value); for (auto& a : attributes) one(a.second); for (Node& k : kids) k.replace(from, to);
    }
};
struct Tree { uint16_t version = 0; Bytes values; Node root; };
inline uint32_t le32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
inline void put(Bytes& o, uint32_t v, int n = 4) { for (int i = 0; i < n; i++) o.push_back((uint8_t)(v >> 8 * i)); }
inline bool read(const Bytes& d, Tree& t, const Unpack& unpack) {
    if (d.size() < 32 || memcmp(d.data(), "BXML", 4) || le32(&d[28])) return false; const uint32_t flags = d[6] | d[7] << 8, strings = le32(&d[8]), text = le32(&d[12]), values = le32(&d[16]), attributes = le32(&d[20]), nodes = le32(&d[24]);
    if (flags > 1 || text > 1 << 20 || values > 1 << 20 || attributes > 100000 || nodes > 100000 || !nodes) return false; const size_t all = (size_t)text + values + 12 * (size_t)attributes + 32 * (size_t)nodes; Bytes b;
    if (flags) { if (d.size() < 36 || le32(&d[32]) > d.size() - 36) return false; b.resize(all); if (!unpack(&d[36], le32(&d[32]), b.data(), all)) return false; } else { if (d.size() - 32 != all) return false; b.assign(d.begin() + 32, d.end()); }
    std::vector<std::string> s; for (size_t i = 0; i < text;) { const char* p = (const char*)&b[i]; const size_t n = strnlen(p, text - i); if (i + n == text) return false; s.push_back(std::string(p, n)); i += n + 1; } if (s.size() != strings) return false;
    t.version = (uint16_t)(d[4] | d[5] << 8); t.values.assign(b.begin() + text, b.begin() + text + values); const uint8_t *a = b.data() + text + values, *n = a + 12 * (size_t)attributes; uint32_t seen = 0;
    auto value = [&](uint32_t at, uint32_t count, uint32_t type, Value& v) { if (count > 0xFFFF || type > 0xFFFF) return false; v = { at, (uint16_t)count, (uint16_t)type, {} }; if (type == 1) { if (at >= s.size()) return false; v.text = s[at]; } else if (type && at >= values) return false; return true; };
    std::function<bool(uint32_t, Node&, int)> node = [&](uint32_t i, Node& o, int deep) {
        const uint8_t* p = n + 32 * (size_t)i; const uint32_t name = le32(p), kid = le32(p + 16), kids = le32(p + 20), first = le32(p + 24), count = le32(p + 28); if (++seen > nodes || deep > 40 || name >= s.size() || kids > nodes || (kids && (kid <= i || kid > nodes - kids)) || count > attributes || (count && first > attributes - count)) return false;
        o.name = s[name]; if (!value(le32(p + 4), le32(p + 8), le32(p + 12), o.value)) return false;
        for (uint32_t k = first; k < first + count; k++) { const uint8_t* q = a + 12 * (size_t)k; Value v; if (le32(q) >= s.size() || !value(le32(q + 4), q[8] | q[9] << 8, q[10] | q[11] << 8, v)) return false; o.attributes.push_back({ s[le32(q)], v }); }
        o.kids.resize(kids); for (uint32_t k = 0; k < kids; k++) if (!node(kid + k, o.kids[k], deep + 1)) return false; return true;
    };
    return node(0, t.root, 0) && seen == nodes;
}
inline Bytes write(const Tree& t) {                                      // not packed: the game reads that as well
    std::map<std::string, uint32_t> known; Bytes text, attributes, nodes; uint32_t strings = 0, a = 0, n = 0; auto s = [&](const std::string& x) { auto [i, fresh] = known.insert({ x, strings }); if (fresh) { text.insert(text.end(), x.begin(), x.end()); text.push_back(0); strings++; } return i->second; };
    std::vector<const Node*> row{ &t.root }; n = 1;
    for (size_t i = 0; i < row.size(); i++) {                            // one level after the other: so the children of each lie side by side
        const Node& x = *row[i]; put(nodes, s(x.name)); put(nodes, x.value.type == 1 ? s(x.value.text) : x.value.at); put(nodes, x.value.count); put(nodes, x.value.type); put(nodes, n); put(nodes, (uint32_t)x.kids.size()); put(nodes, a); put(nodes, (uint32_t)x.attributes.size());
        for (auto& [k, v] : x.attributes) { put(attributes, s(k)); put(attributes, v.type == 1 ? s(v.text) : v.at); put(attributes, v.count, 2); put(attributes, v.type, 2); a++; } for (const Node& k : x.kids) row.push_back(&k), n++;
    }
    Bytes o{ 'B', 'X', 'M', 'L' }; put(o, t.version, 2); put(o, 0, 2); put(o, strings); put(o, (uint32_t)text.size()); put(o, (uint32_t)t.values.size()); put(o, a); put(o, n); put(o, 0); for (const Bytes* p : { (const Bytes*)&text, &t.values, (const Bytes*)&attributes, (const Bytes*)&nodes }) o.insert(o.end(), p->begin(), p->end()); return o;
}
}
