/*
 * Port of the drop_animations path of _is_event_animated in JavascriptSubtitlesOctopus
 * (https://github.com/jellyfin/JavascriptSubtitlesOctopus/blob/2d4ec9b16a639f23733cd32982e09e0eb757f092/src/SubtitleOctopus.cpp),
 * so events render as they do in the Jellyfin web client.
 *
 * Copyright (c) 2017-2021 JavascriptSubtitlesOctopus contributors, MIT License.
 */
#include <string.h>
#include "AssDropAnimations.h"

static void removeTag(char *begin, char *end) {
    if (end >= begin) memset(begin, ' ', end - begin + 1);
}

// begin is the first character after the backslash, end the last readable one.
static int isAnimatedTag(const char *begin, const char *end) {
    if (end <= begin) return 0;
    size_t length = end - begin + 1;

#define SIMPLE(tag)  (sizeof(tag) - 1 < length && !strncmp(begin, tag, sizeof(tag) - 1))
#define COMPLEX(tag) (SIMPLE(tag) && (begin[sizeof(tag) - 1] == '(' \
                        || begin[sizeof(tag) - 1] == ' ' || begin[sizeof(tag) - 1] == '\t'))
    switch (begin[0]) {
        case 'k':
        case 'K':
            return 1;
        case 't':
            // Nested simple \t tags are missed, as in the reference.
            return COMPLEX("t");
        case 'm':
            return COMPLEX("move");
        case 'f':
            return COMPLEX("fad") || COMPLEX("fade");
    }
    return 0;
#undef COMPLEX
#undef SIMPLE
}

// start and end are the characters just inside { and }.
static void dropBlockAnimations(char *start, char *end) {
    char *tagStart = NULL;
    for (char *p = start; p <= end; p++) {
        if (*p != '\\') continue;
        // A \t blanks only up to the next backslash, leaving the rest of its arguments, as in the reference.
        if (tagStart && isAnimatedTag(tagStart + 1, p - 1)) removeTag(tagStart, p - 1);
        tagStart = p;
    }
    if (tagStart && isAnimatedTag(tagStart + 1, end)) removeTag(tagStart, end);
}

void assDropAnimations(ASS_Track *track, int firstEvent) {
    for (int i = firstEvent; i < track->n_events; i++) {
        ASS_Event *event = &track->events[i];
        if (event->Effect) event->Effect[0] = '\0';

        // Only closed blocks are override blocks, and libass lets \{ escape one.
        char *blockStart = NULL;
        for (char *p = event->Text; *p; p++) {
            if (*p == '{') {
                if (!blockStart && (p == event->Text || p[-1] != '\\')) blockStart = p;
            } else if (*p == '}') {
                if (blockStart && p - blockStart > 2) dropBlockAnimations(blockStart + 1, p - 1);
                blockStart = NULL;
            }
        }
    }
}
