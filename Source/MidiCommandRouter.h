// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once
#include <array>
#include <atomic>
#include <cstdint>

namespace lr608::midiCommands
{
enum Kind : unsigned { none, noteOn, noteOff, cc, program, bend, pressure, polyPressure };
enum Mode : unsigned { trigger, increment, decrement, release };
struct Event { unsigned kind = none, channel = 0, number = 0, value = 0; };
struct Binding
{
    unsigned kind = none, channel = 0, number = 0, mode = trigger;
    bool consume = false;
    bool operator== (const Binding&) const = default;
};
inline bool continuous (unsigned k) { return k == cc || k == bend || k == pressure || k == polyPressure; }
inline bool valid (Binding b)
{
    return b.kind == none ? b == Binding{} : b.kind <= polyPressure && b.channel < 16 && b.number < 128
        && b.mode <= release && (continuous (b.kind) || b.mode == trigger)
        && ((b.kind != bend && b.kind != pressure) || b.number == 0)
        && !(b.consume && b.kind == cc && b.number >= 120);
}
inline bool same (Binding b, Event e) { return b.kind == e.kind && b.channel == e.channel && b.number == e.number; }
inline bool conflicts (Binding a, Binding b)
{
    if (a.kind == none || !same (a, {b.kind,b.channel,b.number,0})) return false;
    if (!continuous (a.kind)) return true;
    const auto rising = [] (unsigned m) { return m == trigger || m == increment; };
    return rising (a.mode) == rising (b.mode);
}
inline Event decode (const unsigned char* bytes, int size) noexcept
{
    if (size < 2 || bytes[0] < 0x80 || bytes[0] >= 0xf0 || bytes[1] > 127) return {};
    const unsigned ch = bytes[0] & 15, n = bytes[1];
    const unsigned type = bytes[0] & 0xf0;
    if (type == 0xc0) return {program,ch,n,0};
    if (type == 0xd0) return {pressure,ch,0,n};
    if (size < 3 || bytes[2] > 127) return {};
    const unsigned v = bytes[2];
    switch (type) {
        case 0x80: return {noteOff,ch,n,v};
        case 0x90: return {v ? noteOn : noteOff,ch,n,v};
        case 0xa0: return {polyPressure,ch,n,v};
        case 0xb0: return {cc,ch,n,v};
        case 0xe0: return {bend,ch,0,(v << 7) | n}; // full 14-bit pitch wheel
        default: return {};
    }
}
inline bool fires (Binding b, Event e, int previous) noexcept
{
    if (!continuous (b.kind)) return true;
    const int v = static_cast<int> (e.value);
    const int threshold = b.kind == bend ? 8192 : 64;
    switch (b.mode) {
        case increment: return previous >= 0 && v > previous;
        case decrement: return previous >= 0 && v < previous;
        case release: return previous >= threshold && v < threshold;
        default: return previous < threshold && v >= threshold;
    }
}
// All published words are atomic; the audio thread never locks or allocates.
// A generation tags each queued message so a closed/reopened or changed context
// cannot execute stale actions. Configuration is written only on the UI thread.
inline constexpr unsigned learn = 32;
inline constexpr unsigned modeMask = 63;
struct Action { unsigned token = 0; int row = -1; Event event; };
template <std::size_t Rows> class Router
{
public:
    Router() { for (auto& a : last) a.fill (-1); }
    void configure (const std::array<Binding, Rows>& bindings, const std::array<unsigned, Rows>& scopes) noexcept
    {
        setMode (0, true);
        hasBindings = false;
        for (std::size_t i = 0; i < Rows; ++i)
        {
            auto b = bindings[i];
            if (!valid (b)) b = {};
            hasBindings |= b.kind != none;
            entries[i].store (b.kind | (b.channel << 3) | (b.number << 7) | (b.mode << 14)
                              | (unsigned (b.consume) << 16) | ((scopes[i] & 31) << 17), std::memory_order_relaxed);
        }
    }
    void setMode (unsigned mode, bool force = false) noexcept
    {
        if (mode != learn && !hasBindings) mode = 0;
        const auto old = state.load (std::memory_order_relaxed);
        if (force || (old & modeMask) != mode)
            state.store (((old + 64u) & ~modeMask) | mode, std::memory_order_release);
    }
    unsigned token() const noexcept { return state.load (std::memory_order_acquire); }
    bool pop (Action& a) noexcept
    {
        const auto r = read.load (std::memory_order_relaxed);
        if (r == write.load (std::memory_order_acquire)) return false;
        a = queue[r % queue.size()];
        read.store (r + 1, std::memory_order_release);
        return true;
    }
    // Called for every incoming channel event, including while UI is closed,
    // so a consumed note's matching release can never escape to the synth.
    bool process (Event e) noexcept
    {
        if (e.kind == none || e.kind > polyPressure || e.channel >= 16 || e.number >= 128 || e.value >= (e.kind == bend ? 16384u : 128u)) return false;
        const auto t = token(), mode = t & modeMask;
        int previous = -1;
        if (continuous (e.kind))
        {
            auto& v = last[(e.kind * 16 + e.channel)][e.number];
            previous = v; v = static_cast<short> (e.value);
        }
        if (mode == learn && learnedToken != t)
        {
            if (push ({t,-1,e})) learnedToken = t;
        }
        bool eat = false;
        if (mode != 0 && mode != learn)
        {
            for (std::size_t i = 0; i < Rows; ++i)
            {
                const auto word = entries[i].load (std::memory_order_relaxed);
                if (((word >> 17) & mode) == 0 || (word & 7) == none) continue;
                const Binding b {word & 7,(word >> 3) & 15,(word >> 7) & 127,(word >> 14) & 3,((word >> 16) & 1) != 0};
                // A consumed Note Off binding reserves its matching Note On too.
                if (e.kind == noteOn && b.kind == noteOff && b.channel == e.channel && b.number == e.number && b.consume)
                    eat = true;
                if (!same (b,e)) continue;
                if (token() != t) break;
                const bool fired = fires (b,e,previous);
                const bool queued = !fired || push ({t,static_cast<int>(i),e});
                eat |= b.consume && queued;
            }
            if (token() != t) eat = false;
        }
        auto& suppressed = swallowed[e.channel][e.number];
        auto& forwarded = passed[e.channel][e.number];
        if (e.kind == noteOn)
        {
            // Never mix an intercepted note with a previously forwarded note
            // of the same pitch/channel: MIDI has no per-note identifier.
            if (suppressed != 0 || (eat && forwarded == 0)) { if (suppressed < 65535) ++suppressed; return true; }
            if (forwarded < 65535) ++forwarded;
            return false;
        }
        if (e.kind == noteOff)
        {
            if (suppressed != 0) { --suppressed; return true; }
            if (forwarded != 0) --forwarded;
            return false; // never swallow a release for a sounding note
        }
        if (e.kind == cc && (e.number == 120 || e.number == 123))
        {
            passed[e.channel].fill (0); swallowed[e.channel].fill (0);
            return false;
        }
        return eat;
    }
    void resetAudioState() noexcept
    {
        for (auto& a : last) a.fill (-1);
        for (auto& a : passed) a.fill (0);
        for (auto& a : swallowed) a.fill (0);
    }
private:
    static_assert (std::atomic<unsigned>::is_always_lock_free);
    std::array<std::atomic<unsigned>, Rows> entries {};
    std::atomic<unsigned> state {0}, read {0}, write {0};
    std::array<Action, 256> queue {};
    bool hasBindings = false; // message thread only
    unsigned learnedToken = 0; // audio thread only
    std::array<std::array<short,128>, 8*16> last {};
    std::array<std::array<unsigned short,128>,16> passed {}, swallowed {};
    bool push (Action a) noexcept
    {
        const auto w = write.load (std::memory_order_relaxed);
        if (w - read.load (std::memory_order_acquire) >= queue.size()) return false;
        queue[w % queue.size()] = a;
        write.store (w + 1, std::memory_order_release);
        return true;
    }
};
}
