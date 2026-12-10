package io.github.peerless2012.ass.kt

import androidx.test.ext.junit.runners.AndroidJUnit4
import io.github.peerless2012.ass.Ass
import org.junit.Assert.assertEquals
import org.junit.Test
import org.junit.runner.RunWith

@RunWith(AndroidJUnit4::class)
class AssTrackDropAnimationsTest {

    private val header = """
        [Script Info]
        ScriptType: v4.00+

        [V4+ Styles]
        Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding
        Style: Default,sans-serif,48,&H00FFFFFF,&H000000FF,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,2,0,2,20,20,20,1

        [Events]
        Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text

    """.trimIndent()

    @Test
    fun filtersOnlyEventsReadWhileEnabled() {
        val ass = Ass()
        val track = ass.createTrack()
        track.readBuffer(header.toByteArray())
        val kept = "xx0,0,Default,,0,0,0,Banner;5,{\\fad(100,100)}kept, as read".toByteArray()
        track.readChunk(1000, 1000, kept, 2, kept.size - 2)

        track.dropAnimations = true
        val dropped = "xx1,2,Default,,0,0,0,Banner;5,{\\fad(100,100)\\b1}a, b, c".toByteArray()
        track.readChunk(3000, 500, dropped, 2, dropped.size - 2)
        val script = "xx$header\nDialogue: 0,0:00:05.00,0:00:06.00,Default,,0,0,0,,{\\move(0,0,9,9)}moving\n".toByteArray()
        track.readBuffer(script, 2, script.size - 2)

        val events = track.getEvents()!!
        assertEquals(listOf("{\\fad(100,100)}kept, as read", "{             \\b1}a, b, c", "{              }moving"), events.map { it.text })
        assertEquals(listOf("Banner;5", "", ""), events.map { it.effect })
        assertEquals(listOf(1000L, 3000L, 5000L), events.map { it.start })
        ass.release()
    }
}
