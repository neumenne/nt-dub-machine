#pragma once
#include <stddef.h>
#include <distingnt/api.h>

// Firmware 1.19.0 uses API 14 (distingNT_API tag v1.19.0, commit 6975a630). Keep the entire
// official header pinned, not just the value returned by pluginEntry. An older or newer SDK
// must fail compilation. Plugins built this way need firmware 1.19.0 or later.
static_assert(kNT_apiVersionCurrent == kNT_apiVersion14,
              "NT Dub Machine requires the audited API14 SDK header");
static_assert(kNT_apiVersion14 == 14, "Unexpected API version encoding");
static_assert(kNT_lastBus == 64, "Unexpected bus contract");
static_assert(NT_MULTICHAR('N', 'D', 'b', '1') == 0x3162444e,
              "Preserve the existing NDb1 algorithm identity");
// Enum values this plugin passes to the firmware. A renumbered header must not compile.
static_assert(kNT_selector_version == 0 && kNT_selector_numFactories == 1 &&
                  kNT_selector_factoryInfo == 2,
              "Selector encoding changed");
static_assert(kNT_unitNone == 0 && kNT_unitEnum == 1 && kNT_unitPercent == 4 &&
                  kNT_unitHz == 5 && kNT_unitBPM == 14,
              "Parameter unit encoding changed");
static_assert(kNT_unitAudioInput == 100 && kNT_unitOutputMode == 104,
              "Routing unit encoding changed");
static_assert(kNT_unitHasStrings == 16 && kNT_unitConfirm == 17 && kNT_parameterStringSize == 64,
              "String / confirm unit encoding changed");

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
static_assert(sizeof(_NT_factory) == 96, "Factory must use the complete API14 layout");
static_assert(offsetof(_NT_factory, calculateRequirements) == 28, "Requirements slot");
static_assert(offsetof(_NT_factory, construct) == 32, "Constructor slot");
static_assert(offsetof(_NT_factory, step) == 40, "Audio callback slot");
static_assert(offsetof(_NT_factory, draw) == 44, "Drawing callback slot");
static_assert(offsetof(_NT_factory, tags) == 56, "Tags slot");
static_assert(offsetof(_NT_factory, serialise) == 72, "Serialise slot");
static_assert(offsetof(_NT_factory, deserialise) == 76, "Deserialise slot");
static_assert(offsetof(_NT_factory, parameterString) == 88, "API13 slot");
static_assert(offsetof(_NT_factory, stringParameterBuffer) == 92, "Last API14 slot");
#endif
