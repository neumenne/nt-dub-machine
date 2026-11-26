#pragma once
#include <stdint.h>
namespace dub {
// Four user memories for the sound. A slot keeps the values of ALL parameters by position
// (positions never change: parameters are only appended). Which of them a recall applies is
// the adapter's decision, so a parameter can change class later without touching saved slots.
// Storage-neutral on purpose: today the adapter writes the records into the NT preset; a file
// on the SD card can be added as a second place for the same records (design:
// docs/design/step6a-user-slots.md).
// No allocation; everything lives in the algorithm's SRAM.
class UserSlots {
  public:
    enum { kSlots = 4, kCapacity = 64 };
    struct Record {
        uint8_t count = 0; // parameters the saving build had; 0 = empty slot
        int16_t v[kCapacity] = {};
    };
    bool empty(int slot) const {
        return count(slot) == 0;
    }
    int count(int slot) const {
        return valid(slot) ? record[slot].count : 0;
    }
    // The stored value, or 0 beyond what the slot holds.
    int16_t value(int slot, int index) const {
        return (valid(slot) && index >= 0 && index < record[slot].count) ? record[slot].v[index]
                                                                          : (int16_t)0;
    }
    // Replace a slot. n is cut to the capacity; n <= 0 empties it.
    void store(int slot, const int16_t *values, int n) {
        if (!valid(slot))
            return;
        if (n > kCapacity)
            n = kCapacity;
        if (n < 0 || !values)
            n = 0;
        ++generation;
        Record &r = record[slot];
        r.count = 0; // never a full-looking slot with mixed contents
        for (int i = 0; i < n; ++i)
            r.v[i] = values[i];
        r.count = (uint8_t)n;
        ++generation;
    }
    void clear(int slot) {
        store(slot, nullptr, 0);
    }
    // True while a store is in progress (seen by a caller that interrupted it).
    bool busy() const {
        return (generation & 1u) != 0;
    }
    // A consistent copy for a reader that the audio callback may interrupt (the NT calls
    // serialise outside the audio callback): repeat if a store was in progress or happened in
    // between. If no clean copy can be made the result is an empty record, never a torn one.
    void snapshot(int slot, Record &out) const {
        out.count = 0;
        if (!valid(slot))
            return;
        for (int attempt = 0; attempt < 4; ++attempt) {
            uint32_t before = generation;
            if (before & 1u)
                continue;
            const Record &r = record[slot];
            int n = r.count <= kCapacity ? r.count : 0;
            for (int i = 0; i < n; ++i)
                out.v[i] = r.v[i];
            out.count = (uint8_t)n;
            if (before == generation)
                return;
        }
        out.count = 0;
    }

  private:
    static bool valid(int slot) {
        return slot >= 0 && slot < kSlots;
    }
    Record record[kSlots];
    volatile uint32_t generation = 0;
};
} // namespace dub
