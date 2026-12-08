#include <gtest/gtest.h>

#include <iterator>
#include <string>

#include "AssDropAnimations.h"

namespace {

constexpr const char* kHeader = R"([Script Info]
ScriptType: v4.00+
PlayResX: 1280
PlayResY: 720

[V4+ Styles]
Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding
Style: Default,sans-serif,48,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,2,0,2,20,20,20,1

[Events]
Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text
)";

struct Case {
    const char* effect;
    const char* text;
    const char* expected;
};

// Expected texts are the output of the reference, _is_event_animated(event, true) in JavascriptSubtitlesOctopus
// src/SubtitleOctopus.cpp at 2d4ec9b, including its leftovers such as the closing parenthesis of a \t.
const Case kCases[] = {
    {"", R"(Hello, world, with commas)",
     R"(Hello, world, with commas)"},
    {"", R"({\an8\pos(640,100)}Top sign)",
     R"({\an8\pos(640,100)}Top sign)"},
    {"", R"({\move(100,600,1100,600,0,3000)}Moving)",
     R"({                              }Moving)"},
    {"", R"({\pos(640,200)\fad(500,500)}Fading)",
     R"({\pos(640,200)             }Fading)"},
    {"", R"({\pos(640,260)\fade(255,0,255,0,500,4000,5000)}Complex fade)",
     R"({\pos(640,260)                                }Complex fade)"},
    {"", R"({\pos(640,320)\k20}Ka{\kf30}ra{\ko40}o{\K50}ke)",
     R"({\pos(640,320)    }Ka{     }ra{     }o{    }ke)"},
    {"Banner;5;0;20", R"(Banner text)",
     R"(Banner text)"},
    {"Scroll up;100;600;10;0", R"(Scrolling)",
     R"(Scrolling)"},
    {"", R"({\pos(640,380)\t(0,1000,\clip(0,0,640,720))\clip(0,0,100,720)}Clip transform)",
     R"({\pos(640,380)          \clip(0,0,640,720))\clip(0,0,100,720)}Clip transform)"},
    {"", R"({\pos(640,440)\t(0,200,\blur5)\b1}Blur bold)",
     R"({\pos(640,440)         \blur5)\b1}Blur bold)"},
    {"", R"({\pos(640,500)\fscx50\t(1000,2000,\fscx150)}Grow)",
     R"({\pos(640,500)\fscx50             \fscx150)}Grow)"},
    {"", R"({\pos(200,200)\p1}m 0 0 l 100 0 100 100 0 100{\p0})",
     R"({\pos(200,200)\p1}m 0 0 l 100 0 100 100 0 100{\p0})"},
    {"", R"({\move(300,300,600,400)\fad(200,200)\t(\frz360)\p1}m 0 -10 l 3 -3 10 0 3 3 0 10 -3 3 -10 0 -3 -3{\p0})",
     R"({                                      \frz360)\p1}m 0 -10 l 3 -3 10 0 3 3 0 10 -3 3 -10 0 -3 -3{\p0})"},
    {"", R"({\pos(640,560)}\{\move(1,2,3,4)} not a block {\fad(100,100)}x)",
     R"({\pos(640,560)}\{\move(1,2,3,4)} not a block {             }x)"},
    {"", R"({\pos(640,620)\fad(100,100) unclosed)",
     R"({\pos(640,620)\fad(100,100) unclosed)"},
    {"", R"({\move (100,100,200,200)}space move)",
     R"({                       }space move)"},
    {"", R"({\pos(900,100)\t(0,500,\fscx120\t\frz10)}nested)",
     R"({\pos(900,100)         \fscx120\t\frz10)}nested)"},
    {"", R"({\pos(900,160)\fs40\fn Arial\fax0.2}not animated)",
     R"({\pos(900,160)\fs40\fn Arial\fax0.2}not animated)"},
};

// Like AssTrack.readBuffer: the script sits at an offset in a larger buffer.
TEST(AssDropAnimationsTest, FullScriptMatchesReference) {
    std::string script = kHeader;
    for (const Case& c : kCases) {
        script += std::string("Dialogue: 0,0:00:01.00,0:00:02.00,Default,,0,0,0,") + c.effect + "," + c.text + "\n";
    }
    std::string buffer = "head" + script + "tail";

    ASS_Library* library = ass_library_init();
    ASS_Track* track = ass_new_track(library);
    ass_process_data(track, &buffer[4], static_cast<int>(script.size()));
    assDropAnimations(track, 0);

    ASSERT_EQ(track->n_events, static_cast<int>(std::size(kCases)));
    for (int i = 0; i < track->n_events; i++) {
        const ASS_Event& event = track->events[i];
        EXPECT_STREQ(event.Text, kCases[i].expected) << "event " << i;
        EXPECT_STREQ(event.Effect, "") << "event " << i;
        EXPECT_EQ(event.Start, 1000);
        EXPECT_EQ(event.Duration, 1000);
    }
    ass_free_track(track);
    ass_library_done(library);
}

// Like AssTrack.readChunk: Matroska blocks at an offset, filtering only the events each call adds.
TEST(AssDropAnimationsTest, ChunksFilterOnlyNewEvents) {
    ASS_Library* library = ass_library_init();
    ASS_Track* track = ass_new_track(library);
    std::string header = kHeader;
    ass_process_codec_private(track, &header[0], static_cast<int>(header.size()));

    std::string kept = "xx0,0,Default,,0,0,0,,{\\fad(100,100)}kept, as read";
    ass_process_chunk(track, &kept[2], static_cast<int>(kept.size() - 2), 1000, 1000);

    std::string dropped = "xx1,2,Default,,0,0,0,Banner;5,{\\fad(100,100)\\b1}a, b, c";
    int firstEvent = track->n_events;
    ass_process_chunk(track, &dropped[2], static_cast<int>(dropped.size() - 2), 3000, 500);
    assDropAnimations(track, firstEvent);

    ASSERT_EQ(track->n_events, 2);
    EXPECT_STREQ(track->events[0].Text, "{\\fad(100,100)}kept, as read");
    EXPECT_STREQ(track->events[1].Text, "{             \\b1}a, b, c");
    EXPECT_STREQ(track->events[1].Effect, "");
    EXPECT_EQ(track->events[1].Layer, 2);
    EXPECT_EQ(track->events[1].Start, 3000);
    EXPECT_EQ(track->events[1].Duration, 500);
    ass_free_track(track);
    ass_library_done(library);
}

}  // namespace
