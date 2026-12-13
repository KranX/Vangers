#ifndef VANGERS_UI_ACTINT_COUNTER_SOURCE_H
#define VANGERS_UI_ACTINT_COUNTER_SOURCE_H

#include <string>

namespace vangers::ui {

// Rebuilds the static CounterPanel fields (list, id, type, geometry, anchor,
// max length, flags, font, color, hspace and optional IBS name) from the
// generated source data in scripts/data/actint/hud_counters/<variant>.lua.
// Values, value pointers and the IBS object remain runtime state and are not
// replaced. The compiled counters are the fallback and the parity oracle:
// their static fields are compared and swapped in place, so list positions and
// call sites stay valid.
bool LoadSourceActIntCounters(bool russian, bool low_res, std::string *error);

// True after the source-built counter fields replaced the compiled ones.
bool SourceActIntCountersActive();

// First difference between the source fields and the compiled counters that
// were active before the swap, or "ok". The comparison is migration scaffolding
// and goes away with the compiled counter block.
std::string SourceActIntCountersParityReport();

} // namespace vangers::ui

#endif // VANGERS_UI_ACTINT_COUNTER_SOURCE_H
