// vr/gpu_marks.h - our own GPU passes named for DRED (crash batches 2026-11-29 / 12-01, group A: seven players' DEVICE_HUNG inside
// "d2rvr no-reshade depth copy list" at a DrawInstanced, and the report could only say "events open at the stop: none named (0 texts in this
// list)" - that one list carries the depth copy, every pass of our effect, the dome bake, the overlays and the capture).
//
// A BeginEvent / EndEvent pair (the PIX text form: metadata 0, a UTF-16 string with its terminator) around each such pass. With [debug] dred and
// dred_events (DRED 1.2's breadcrumb texts, gpufault::EnableDredEvents) the runtime keeps each event's text, and vr/gpu_fault.cpp's report names the
// pass the GPU stopped in ("events open at the stop (2 deep): d2rvr fx D2R_DepthFog.fx > d2rvr fx pass Fog/PS_Fog"). Nothing else reads them.
// Diagnostics only: the commands drawn are the same; a pair costs two breadcrumbs and the text's copy, a few a present. Off (no pairs at all) unless
// DRED's texts were turned on - g_on is set once, before the game's device, by EnableDredEvents, and never cleared.
#pragma once

#include <d3d12.h>

#include <atomic>
#include <cwchar>

namespace gpumark {

inline std::atomic<bool> g_on{false};

inline bool On() { return g_on.load(std::memory_order_relaxed); }

// The size BeginEvent is given for a text: its UTF-16 units with the terminator, in bytes (0 for none).
inline unsigned TextBytes(const wchar_t* text) { return text ? (unsigned)((wcslen(text) + 1) * sizeof(wchar_t)) : 0u; }

// "d2rvr <prefix><ascii>" widened into `out` (cut to fit, always terminated): a pass's name from a narrow string, no allocation.
inline void Widen(const wchar_t* prefix, const char* ascii, wchar_t* out, size_t cap) {
    if (!out || !cap) return;
    size_t n = 0;
    for (const wchar_t* p = prefix; p && *p && n + 1 < cap; ++p) out[n++] = *p;
    for (const char* p = ascii; p && *p && n + 1 < cap; ++p) out[n++] = (wchar_t)(unsigned char)*p;
    out[n] = 0;
}

inline bool Begin(ID3D12GraphicsCommandList* l, const wchar_t* text) {
    if (!l || !text || !On()) return false;
    l->BeginEvent(0 /* WINPIX_EVENT_UNICODE_VERSION: the data is a UTF-16 string */, text, TextBytes(text));
    return true;
}
inline void End(ID3D12GraphicsCommandList* l, bool begun) {
    if (l && begun) l->EndEvent();
}

// A pass named for its scope: ended where it was begun, also on an early return.
class Scope {
public:
    Scope(ID3D12GraphicsCommandList* l, const wchar_t* text) : l_(l), begun_(Begin(l, text)) {}
    ~Scope() { End(l_, begun_); }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;

private:
    ID3D12GraphicsCommandList* l_;
    bool begun_;
};

}  // namespace gpumark
