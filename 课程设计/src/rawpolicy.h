#ifndef RAWPOLICY_H
#define RAWPOLICY_H
// Raw-board policy CNN: 2-state board (stm/opp) -> 225-cell move logits.
// out[(x-1)*N+(y-1)], returns true on success. Only called at root.
bool rawPolicyRoot(int stm, float out[], int last);
#endif
