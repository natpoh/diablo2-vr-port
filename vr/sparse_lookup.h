// vr/sparse_lookup.h - an entity's slot in one of the renderer's component storages, found the way the renderer's own views find it (a sparse set:
// a page table of 256-slot pages, a packed list of the entities in dense order, their components in the same order). Pure: the memory is read through
// the caller's `read` (guarded in the game: vr/knock_props.cpp Storage::Dense), so cleanroom/tests/death_ragdoll_test.cpp walks it on a fake one.
//
// 0.226.3 (crash group H, rows 379 and 435): the parts hung on dead bodies were written through a component pointer kept from when the hook handed it;
// the storage moves and frees its component arrays, so that pointer can name freed memory that still holds the old bytes. Now every write finds the
// entity here first, each time, and writes only into the component the storage holds for it now (vr/knock_down.cpp WriteHang).
#pragma once

#include <cstddef>
#include <cstdint>

namespace sparselookup {

constexpr uint32_t kNoSlot = 0xFFFFFu;     // a page slot's low 20 bits: no component for this entity
constexpr uint32_t kPageSlots = 256;       // entities a page holds (the id's low 8 bits)
constexpr uint32_t kMaxPages = 0x1000;     // the id's next 12 bits

// The dense index of `entity` in the storage whose page table runs [sparse, sparseEnd) (8 bytes a page pointer), whose packed ids start at `packed`
// (4 bytes each, `count` of them): its page, its slot there, and the packed id at that index the very same id - generation bits and all, so an entity
// the game freed (and a slot it gave to another since) is not found. read(at, out, bytes) -> false when the memory does not read.
template <class Read>
bool DenseIndex(uintptr_t sparse, uintptr_t sparseEnd, uintptr_t packed, size_t count, uint32_t entity, uint32_t& index, Read read) {
    const size_t page = (entity >> 8) & (kMaxPages - 1);
    if (sparseEnd < sparse || page >= (sparseEnd - sparse) / 8) return false;
    uint64_t pagePtr = 0;
    if (!read(sparse + page * 8, &pagePtr, sizeof pagePtr) || !pagePtr) return false;
    uint32_t v = 0;
    if (!read(static_cast<uintptr_t>(pagePtr) + (entity & (kPageSlots - 1)) * 4, &v, sizeof v)) return false;
    v &= kNoSlot;
    if (v == kNoSlot || v >= count) return false;
    uint32_t back = 0;
    if (!read(packed + uintptr_t(v) * 4, &back, sizeof back) || back != entity) return false;
    index = v;
    return true;
}

}  // namespace sparselookup
