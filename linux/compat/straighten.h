// SPDX-License-Identifier: GPL-3.0-or-later
// Some of the game's translated shaders walk their branches as a state machine: while (true) switch (pc) { case 0: ... pc = 30; continue; ... }.
// Mesa's Turnip compiles that into code that can take 200 ms for one pane of glass. When every jump goes forwards the loop is not needed:
// straighten() gives the same shader as nested ifs. Anything that does not have exactly the known form is left alone (an empty result).
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <vector>
namespace fivedeck {
using Words = std::vector<std::uint32_t>;
namespace detail {
enum : std::uint32_t { Name = 5, TypePointer = 32, Constant = 43, Function = 54, FunctionParameter = 55, FunctionEnd = 56, Variable = 59, Load = 61, Store = 62, Decorate = 71, Phi = 245, LoopMerge = 246, SelectionMerge = 247,
    Label = 248, Branch = 249, BranchConditional = 250, Switch = 251, Kill = 252, Return = 253, ReturnValue = 254, Unreachable = 255, Terminate = 4416 };
struct Ins { std::uint32_t op; Words a; };
struct Block { std::uint32_t id = 0; std::vector<Ins> phis, body; Ins merge{0, {}}, end{0, {}}; };
// Where an instruction's result and its operand ids are. False: an instruction this code does not know.
inline bool ids(const Ins& i, int& result, std::vector<std::size_t>& uses) {
    result = -1; uses.clear(); const std::size_t n = i.a.size(); std::size_t from = 0, to = n;
    const auto some = [&](std::size_t a, std::size_t b) { for (std::size_t k = a; k < b && k < n; ++k) uses.push_back(k); };
    switch (i.op) {
    case Store: some(0, 2); return true;                                            // (then the memory operands)
    case Kill: case Return: case Unreachable: case Terminate: case 5380: return true;
    case ReturnValue: case BranchConditional: case Switch: some(0, 1); return true;  // (labels are handled apart)
    case Branch: return true;
    case Variable: result = 1; return n == 3;
    case Load: result = 1; some(2, 3); return true;
    case 12: result = 1; some(4, n); return true;                                   // ExtInst: set and number
    case 81: result = 1; some(2, 3); return true;                                   // CompositeExtract
    case 82: result = 1; some(2, 4); return true;                                   // CompositeInsert
    case 79: result = 1; some(2, 4); return true;                                   // VectorShuffle
    case 87: case 88: case 95: case 98: result = 1; some(2, 4); some(5, n); return true;                    // ImageSample (implicit, explicit), Fetch, Read: the mask is word 4
    case 89: case 90: case 96: case 97: result = 1; some(2, 5); some(6, n); return true;                    // with a reference or component
    case 65: case 66: case 77: case 78: case 80: case 83: case 84: case 86: case 100: case 103: case 104: case 105: case 106: case 107: case 57: break;
    default: if (!((i.op >= 109 && i.op <= 215) || (i.op >= 4442 && i.op <= 4443) || (i.op >= 224 && i.op <= 242 && false))) return false; // conversions, arithmetic, logic, derivatives
    }
    result = 1; from = 2; some(from, to); return true;
}
}
inline Words straighten(const std::uint32_t* code, std::size_t count) {
    using namespace detail; if (count < 5 || code[0] != 0x07230203) return {};
    std::vector<Ins> prefix, opening; std::vector<Block> blocks; bool inside = false; unsigned functions = 0, loops = 0; std::uint32_t bound = code[3];
    for (std::size_t k = 5; k < count;) {
        const std::uint32_t n = code[k] >> 16, op = code[k] & 0xFFFF; if (!n || k + n > count) return {}; Ins i{op, Words(code + k + 1, code + k + n)}; k += n;
        if (op == Function) { if (++functions > 1) return {}; inside = true; opening.push_back(std::move(i)); continue; }
        if (!inside) { prefix.push_back(std::move(i)); continue; }
        if (op == FunctionEnd) continue;
        if (op == Label) { blocks.emplace_back(); blocks.back().id = i.a[0]; continue; }
        if (blocks.empty()) { opening.push_back(std::move(i)); continue; }
        Block& b = blocks.back(); if (op == 8 || op == 317) continue; // (line marks)
        if (op == Phi) b.phis.push_back(std::move(i)); else if (op == LoopMerge || op == SelectionMerge) { loops += op == LoopMerge; b.merge = std::move(i); }
        else if ((op >= Branch && op <= Unreachable) || op == Terminate) b.end = std::move(i); else b.body.push_back(std::move(i));
    }
    if (functions != 1 || loops != 1) return {};
    for (const Ins& i : prefix) if (i.op == 15 && i.a[0] != 4) return {}; // pixel shaders only: they are the slow ones
    std::unordered_map<std::uint32_t, std::size_t> at; std::unordered_map<std::uint32_t, std::uint32_t> number; std::map<std::uint32_t, std::uint32_t> pointers;
    for (std::size_t i = 0; i < blocks.size(); ++i) { at[blocks[i].id] = i; if (!blocks[i].end.op) return {}; }
    for (const Ins& i : prefix) { if (i.op == Constant && i.a.size() == 3) number[i.a[1]] = i.a[2]; if (i.op == TypePointer && i.a[1] == 7) pointers[i.a[2]] = i.a[0]; }
    const auto next = [&](const Block& b) { const Words& a = b.end.a; Words r; if (b.end.op == Branch) r = {a[0]}; else if (b.end.op == BranchConditional) r = {a[1], a[2]}; else if (b.end.op == Switch) { r = {a[1]}; for (std::size_t k = 3; k < a.size(); k += 2) r.push_back(a[k]); } return r; };
    // the machine: head (phis) -> choose (the switch on pc) -> cases ... -> join (after the switch) -> out; again (the continue block) -> head
    const Block *head = nullptr, *again, *choose, *join; for (const Block& b : blocks) if (b.merge.op == LoopMerge) head = &b;
    if (!head->body.empty() || head->end.op != Branch || !at.count(head->merge.a[1]) || !at.count(head->end.a[0])) return {};
    again = &blocks[at[head->merge.a[1]]]; choose = &blocks[at[head->end.a[0]]];
    if (!again->body.empty() || again->end.op != Branch || again->end.a[0] != head->id || again->merge.op) return {};
    if (!choose->phis.empty() || !choose->body.empty() || choose->end.op != Switch || choose->merge.op != SelectionMerge || choose->end.a[1] != choose->merge.a[0]) return {};
    join = &blocks[at[choose->merge.a[0]]]; if (join->end.op != Branch || join->end.a[0] != head->merge.a[0] || join->merge.op) return {};
    std::unordered_map<std::uint32_t, std::uint32_t> cases, caseOf; for (std::size_t k = 2; k + 1 < choose->end.a.size(); k += 2) { cases[choose->end.a[k]] = choose->end.a[k + 1]; if (caseOf.count(choose->end.a[k + 1])) return {}; caseOf[choose->end.a[k + 1]] = choose->end.a[k]; }
    const auto from = [](const Ins& phi, std::uint32_t pred) { for (std::size_t k = 2; k + 1 < phi.a.size(); k += 2) if (phi.a[k + 1] == pred) return phi.a[k]; return 0u; };
    std::unordered_map<std::uint32_t, std::size_t> state, latch; std::size_t pc = ~std::size_t{0};
    for (std::size_t i = 0; i < head->phis.size(); ++i) { state[head->phis[i].a[1]] = i; if (head->phis[i].a.size() != 6) return {}; if (head->phis[i].a[1] == choose->end.a[0]) pc = i; }
    for (std::size_t i = 0; i < again->phis.size(); ++i) latch[again->phis[i].a[1]] = i;
    if (pc == ~std::size_t{0}) return {};
    std::uint32_t entry = 0; unsigned entries = 0; for (const Block& b : blocks) for (const std::uint32_t t : next(b)) { if (t == head->id && &b != again) { entry = b.id; ++entries; if (b.end.op != Branch) return {}; } if (t == choose->id && &b != head) return {}; if (t == head->merge.a[0] && &b != join) return {}; }
    if (entries != 1) return {};
    const auto goes = [&](std::uint32_t pred, std::size_t i) { // the state's value when pred starts the next round (or the first)
        if (pred == entry) return from(head->phis[i], entry); const std::uint32_t v = from(head->phis[i], again->id); const auto l = latch.find(v); return l == latch.end() ? v : from(again->phis[l->second], pred); };
    const auto target = [&](std::uint32_t pred) { const auto c = number.find(goes(pred, pc)); if (c == number.end()) return 0u; const auto t = cases.find(c->second); return t == cases.end() ? 0u : t->second; };
    // the graph without the machine, and its order (no circles)
    const auto follow = [&](const Block& b) { Words r = next(b); for (auto& t : r) if (t == head->id || t == again->id) t = target(b.id); return r; };
    std::unordered_map<std::uint32_t, int> mark; std::vector<std::uint32_t> order; bool good = true; const std::uint32_t first = target(entry); if (!first) return {};
    const std::function<void(std::uint32_t)> visit = [&](std::uint32_t id) { if (!good || id == join->id) return; if (!id || !at.count(id) || id == head->id || id == choose->id || id == again->id) { good = false; return; } int& m = mark[id]; if (m == 2) return; if (m == 1) { good = false; return; } m = 1;
        for (const std::uint32_t t : follow(blocks[at[id]])) visit(t); mark[id] = 2; order.push_back(id); };
    visit(first); if (!good) return {};
    // where both ways of a branch meet again (ways that end the shader do not count)
    std::unordered_map<std::uint32_t, std::size_t> rank; std::unordered_map<std::uint32_t, std::uint32_t> meet; rank[join->id] = 0; for (std::size_t i = 0; i < order.size(); ++i) rank[order[i]] = i + 1;
    for (const std::uint32_t id : order) { std::uint32_t m = 0; for (std::uint32_t t : follow(blocks[at[id]])) { if (t != join->id && !meet[t]) continue; if (!m) m = t; while (m != t) { if (rank[m] > rank[t]) m = meet[m]; else t = meet[t]; } } meet[id] = m; } // (0: it never returns)
    // every phi of the function becomes a variable; what the machine carried from round to round too
    std::unordered_map<std::uint32_t, std::uint32_t> variable; std::vector<Ins> variables; const auto fresh = [&] { return bound++; };
    const auto declare = [&](const Ins& phi) { auto& p = pointers[phi.a[0]]; if (!p) { p = fresh(); prefix.push_back({TypePointer, {p, 7, phi.a[0]}}); } const std::uint32_t v = fresh(); variable[phi.a[1]] = v; variables.push_back({Variable, {p, v, 7}}); };
    for (const Block& b : blocks) if (&b != again) for (const Ins& phi : b.phis) declare(phi);
    std::vector<Ins> out; std::size_t emitted = 0; using Map = std::unordered_map<std::uint32_t, std::uint32_t>; std::unordered_set<std::uint32_t> seen; std::uint32_t here = 0;
    const auto open = [&](std::uint32_t label) { out.push_back({Label, {label}}); here = label; };
    // one block's contents and the stores for the blocks after it; not its last instruction
    const auto contents = [&](const Block& b, Map& map, bool copy) {
        Map loaded; const auto value = [&](std::uint32_t id) { if (const auto s = state.find(id); s != state.end()) { auto& l = loaded[id]; if (!l) { l = fresh(); out.push_back({Load, {head->phis[s->second].a[0], l, variable[id]}}); } return l; } const auto m = map.find(id); return m == map.end() ? id : m->second; };
        for (const Ins& phi : b.phis) { std::uint32_t r = phi.a[1]; if (copy) map[r] = fresh(), r = map[r]; out.push_back({Load, {phi.a[0], r, variable[phi.a[1]]}}); }
        int result; std::vector<std::size_t> uses;
        for (const Ins& i : b.body) { if (!ids(i, result, uses)) { good = false; return Ins{}; } Ins c = i; for (const auto u : uses) c.a[u] = value(c.a[u]); if (result >= 0 && copy) { if (i.op == Variable) { good = false; return Ins{}; } map[i.a[1]] = fresh(); c.a[1] = map[i.a[1]]; } out.push_back(std::move(c)); ++emitted; }
        Ins end = b.end; if (!ids(end, result, uses)) { good = false; return Ins{}; } for (const auto u : uses) end.a[u] = value(end.a[u]);
        std::vector<std::pair<std::uint32_t, std::uint32_t>> stores;
        for (const std::uint32_t t : next(b)) {
            if (t == again->id || t == head->id) {
                if (b.end.op != Branch) { good = false; return Ins{}; }
                std::vector<std::uint32_t> now; for (std::size_t i = 0; i < head->phis.size(); ++i) { const std::uint32_t v = goes(b.id, i); if (!v) { good = false; return Ins{}; } now.push_back(value(v)); if (v != head->phis[i].a[1]) stores.emplace_back(variable[head->phis[i].a[1]], now.back()); }
                for (const Ins& phi : blocks[at[target(b.id)]].phis) { const std::uint32_t v = from(phi, choose->id); if (!v) { good = false; return Ins{}; } const auto s = state.find(v); stores.emplace_back(variable[phi.a[1]], s == state.end() ? value(v) : now[s->second]); }
            } else for (const Ins& phi : blocks[at[t]].phis) { const std::uint32_t v = from(phi, b.id); if (!v) { good = false; return Ins{}; } stores.emplace_back(variable[phi.a[1]], value(v)); }
        }
        for (const auto& [v, x] : stores) out.push_back({Store, {v, x}});
        return end;
    };
    // writes the way from a block to stop into the open label; false when it ends the shader before that
    const std::function<bool(std::uint32_t, std::uint32_t, Map)> write = [&](std::uint32_t id, std::uint32_t stop, Map map) {
        while (id != stop) {
            if (!good || !id || emitted > 60000) { good = false; return false; } const Block& b = blocks[at[id]]; const Ins end = contents(b, map, !seen.insert(id).second); if (!good) return false;
            const Words to = follow(b); if (to.empty()) { out.push_back(end); return false; }
            if (end.op == Branch) { id = to[0]; continue; }
            const std::uint32_t after = meet[id] ? meet[id] : stop, merge = fresh(); Words labels; for (std::size_t k = 0; k < to.size(); ++k) labels.push_back(fresh());
            Ins e = end; if (e.op == BranchConditional) { e.a[1] = labels[0]; e.a[2] = labels[1]; } else { e.a[1] = labels[0]; for (std::size_t k = 1; k < to.size(); ++k) e.a[1 + 2 * k] = labels[k]; }
            out.push_back({SelectionMerge, {merge, 0}}); out.push_back(std::move(e)); bool reached = false;
            for (std::size_t k = 0; k < to.size(); ++k) { open(labels[k]); if (write(to[k], after, map)) { out.push_back({Branch, {merge}}); reached = true; } if (!good) return false; }
            open(merge); if (!reached) { out.push_back({Unreachable, {}}); return false; } id = after;
        }
        return true;
    };
    bool any = false;
    for (const Block& b : blocks) {
        if (&b == head || &b == again || &b == choose || mark.count(b.id)) continue;
        open(b.id); if (&b == &blocks.front()) for (const Ins& v : variables) out.push_back(v); // (variables come first)
        Map none; Ins end = contents(b, none, false); if (!good) return {};
        if (b.id == entry) { const std::uint32_t l = fresh(); out.push_back({Branch, {l}}); open(l); if (!write(first, join->id, {}) || !good) return {}; out.push_back({Branch, {join->id}}); any = true; continue; }
        if (b.merge.op) out.push_back(b.merge);
        out.push_back(std::move(end));
    }
    if (!any || !good) return {};
    std::unordered_set<std::uint32_t> gone; for (const Block* b : {head, again}) for (const Ins& phi : b->phis) gone.insert(phi.a[1]); for (const Block& b : blocks) if (&b == head || &b == again || &b == choose || mark.count(b.id)) gone.insert(b.id);
    Words r(code, code + 5); r[3] = bound; const auto put = [&](const Ins& i) { r.push_back(std::uint32_t(i.a.size() + 1) << 16 | i.op); r.insert(r.end(), i.a.begin(), i.a.end()); };
    for (const Ins& i : prefix) if (!((i.op == Name || i.op == Decorate) && gone.count(i.a[0]))) put(i);
    for (const Ins& i : opening) put(i); for (const Ins& i : out) put(i); put({FunctionEnd, {}}); return r;
}
}
