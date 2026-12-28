#pragma once
#include <stdint.h>

#include "core/journal.h"

// Gets the board out of what it cannot get out of by itself. A hang ends in a
// restart. After several starts in a row that ended badly it is time to stop
// trying and to let the owner into the settings.
namespace Guard {
void begin();                       // call at every start
void feed();                        // still getting somewhere: 3 minutes without this are a hang
void allWell();                     // this wake-up came to its end
bool helpless();                    // too many bad starts in a row
int badStarts();
void tryOnceMore();                 // the next bad start makes it helpless again
Step doing(Step what);              // for the journal, if it ends badly. Returns what it was before
Step wasDoing();                    // when it stopped the last time
bool hung();                        // that is why it has restarted
}
