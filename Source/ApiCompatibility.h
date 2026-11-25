#pragma once
#include <stddef.h>
#include <distingnt/api.h>

// Firmware 1.18.0 uses the pre-API14 contract. Keep the entire official header pinned,
// not just the value returned by pluginEntry. A newer SDK must fail compilation.
static_assert(kNT_apiVersionCurrent == kNT_apiVersion13,
              "NT Dub Machine 0.1.1 requires the audited API13 SDK header");
static_assert(kNT_apiVersion13 == 13, "Unexpected API version encoding");
static_assert(kNT_lastBus == 64, "Unexpected bus contract");
static_assert(NT_MULTICHAR('N', 'D', 'b', '1') == 0x3162444e,
              "Preserve the existing NDb1 algorithm identity");

#if defined(__arm__) || defined(__thumb__)
// ARM EABI data-layout checks for every structure used across the firmware boundary.
static_assert(sizeof(void*) == 4, "Plugin requires the 32-bit ARM ABI");
static_assert(sizeof(_NT_globals) == 24, "Globals ABI mismatch");
static_assert(offsetof(_NT_globals, sampleRate) == 0, "Sample rate offset mismatch");
static_assert(sizeof(_NT_algorithm) == 16, "Algorithm ABI mismatch");
static_assert(offsetof(_NT_algorithm, v) == 12, "Parameter pointer offset mismatch");
static_assert(sizeof(_NT_algorithmRequirements) == 20, "Requirements ABI mismatch");
static_assert(sizeof(_NT_algorithmMemoryPtrs) == 16, "Memory ABI mismatch");
static_assert(sizeof(_NT_parameter) == 16, "Parameter ABI mismatch");
static_assert(offsetof(_NT_parameter, enumStrings) == 12, "Enum ABI mismatch");
static_assert(sizeof(_NT_parameterPage) == 12, "Page ABI mismatch");
static_assert(offsetof(_NT_parameterPage, params) == 8, "Page pointer mismatch");
static_assert(sizeof(_NT_parameterPages) == 8, "Page collection ABI mismatch");
static_assert(sizeof(_NT_specification) == 20, "Specification ABI mismatch");
static_assert(sizeof(_NT_factory) == 92, "Factory must use the complete API13 layout");
static_assert(offsetof(_NT_factory, calculateRequirements) == 28, "Requirements slot");
static_assert(offsetof(_NT_factory, construct) == 32, "Constructor slot");
static_assert(offsetof(_NT_factory, step) == 40, "Audio callback slot");
static_assert(offsetof(_NT_factory, draw) == 44, "Drawing callback slot");
static_assert(offsetof(_NT_factory, tags) == 56, "Tags slot");
static_assert(offsetof(_NT_factory, parameterString) == 88, "Last API13 slot");
#endif
