package io.github.peerless2012.ass

import java.util.concurrent.locks.ReentrantLock
import kotlin.concurrent.withLock

/**
 * @Author peerless2012
 * @Email peerless2012@126.com
 * @DateTime 2025/Jan/05 14:18
 * @Version V1.0
 * @Description
 */
class AssTrack(private val ass: Long, private val lock: ReentrantLock) {

    companion object {

        @JvmStatic
        external fun nativeAssTrackInit(track: Long): Long

        @JvmStatic
        external fun nativeAssTrackGetWidth(track: Long): Int

        @JvmStatic
        external fun nativeAssTrackGetHeight(track: Long): Int

        @JvmStatic
        external fun nativeAssTrackGetEvents(track: Long): Array<AssEvent>?

        @JvmStatic
        external fun nativeAssTrackClearEvents(track: Long)

        @JvmStatic
        external fun nativeAssTrackReadBuffer(track: Long, byteArray: ByteArray, offset: Int, length: Int, dropAnimations: Boolean)

        @JvmStatic
        external fun nativeAssTrackReadChunk(track: Long, start: Long, duration: Long, byteArray: ByteArray, offset: Int, length: Int, dropAnimations: Boolean)

        @JvmStatic
        external fun nativeAssTrackDeinit(track: Long)
    }

    var nativeAssTrack = nativeAssTrackInit(ass)
        private set

    @Volatile
    var released = false
        private set

    /** Makes events read from now on static, see AssHandlerConfig.dropAllAnimations in ass-media. */
    @Volatile
    var dropAnimations = false

    public fun getWidth(): Int {
        lock.withLock {
            if (released || nativeAssTrack == 0L) return 0
            return nativeAssTrackGetWidth(nativeAssTrack)
        }
    }

    public fun getHeight(): Int {
        lock.withLock {
            if (released || nativeAssTrack == 0L) return 0
            return nativeAssTrackGetHeight(nativeAssTrack)
        }
    }

    public fun getEvents(): Array<AssEvent>? {
        lock.withLock {
            if (released || nativeAssTrack == 0L) return null
            return nativeAssTrackGetEvents(nativeAssTrack)
        }
    }

    public fun clearEvent() {
        lock.withLock {
            if (released || nativeAssTrack == 0L) return
            nativeAssTrackClearEvents(nativeAssTrack)
        }
    }

    public fun readBuffer(array: ByteArray, offset: Int = 0, length : Int = array.size) {
        lock.withLock {
            if (released || nativeAssTrack == 0L) return
            nativeAssTrackReadBuffer(nativeAssTrack, array, offset, length, dropAnimations)
        }
    }

    public fun readChunk(start: Long, duration: Long, array: ByteArray, offset: Int = 0, length: Int = array.size) {
        lock.withLock {
            if (released || nativeAssTrack == 0L) return
            nativeAssTrackReadChunk(nativeAssTrack, start, duration, array, offset, length, dropAnimations)
        }
    }

    fun release() {
        lock.withLock {
            if (released) return
            released = true
            if (nativeAssTrack != 0L) {
                nativeAssTrackDeinit(nativeAssTrack)
                nativeAssTrack = 0
            }
        }
    }

    protected fun finalize() {
        release()
    }

}
