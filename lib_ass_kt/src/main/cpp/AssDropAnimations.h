#ifndef ASS_DROP_ANIMATIONS_H
#define ASS_DROP_ANIMATIONS_H

#include "ass/ass.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Makes events from firstEvent onwards static, as SubtitlesOctopus' dropAllAnimations does. */
void assDropAnimations(ASS_Track *track, int firstEvent);

#ifdef __cplusplus
}
#endif

#endif
