#ifndef VANGERS_SURMAP_RNDVAL_COMPAT_H
#define VANGERS_SURMAP_RNDVAL_COMPAT_H

// surmap defines its own RNDVAL in surmap.cpp; keep its standalone build
// independent from the legacy runtime state in src/.
extern unsigned RNDVAL;

#endif // VANGERS_SURMAP_RNDVAL_COMPAT_H
