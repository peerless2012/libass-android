#include <jni.h>
#include <android/bitmap.h>
#include <android/log.h>
#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ass/ass.h"
#include "fontconfig/fontconfig.h"
#include "GLES2/gl2.h"
#include "GLES2/gl2ext.h"
#include "AssOverlay.h"
#include "AssDropAnimations.h"

#define LOG_TAG "SubtitleRenderer"

void assMessageCallback(int level, const char *fmt, va_list args, void *data) {
    if (level > 4) return;

    if (level >= 2) {
        __android_log_vprint(ANDROID_LOG_WARN, LOG_TAG, fmt, args);
    } else {
        __android_log_vprint(ANDROID_LOG_ERROR, LOG_TAG, fmt, args);
    }
}

jlong nativeAssInit(JNIEnv* env, jclass clazz) {
    ASS_Library* assLibrary = ass_library_init();
    ass_set_message_cb(assLibrary, assMessageCallback, env);
    ass_set_extract_fonts(assLibrary, 1);
    return (jlong) assLibrary;
}

void nativeAssAddFont(JNIEnv* env, jclass clazz, jlong ass, jstring name, jbyteArray byteArray) {
    jsize length = (*env)->GetArrayLength(env, byteArray);

    jbyte* bytePtr = (*env)->GetByteArrayElements(env, byteArray, NULL);

    if (bytePtr == NULL) {
        return;
    }
    const char * cName = (*env)->GetStringUTFChars(env, name, NULL);
    ass_add_font(((ASS_Library *) ass), cName, bytePtr, length);
    (*env)->ReleaseByteArrayElements(env, byteArray, bytePtr, 0);
    if (cName != NULL) {
        (*env)->ReleaseStringUTFChars(env, name, cName);
    }
}

void nativeAssClearFont(JNIEnv* env, jclass clazz, jlong ass) {
    ass_clear_fonts((ASS_Library *) ass);
}

void nativeAssDeinit(JNIEnv* env, jclass clazz, jlong ass) {
    if (ass) {
        ass_library_done((ASS_Library *) ass);
    }
}

static JNINativeMethod method_table[] = {
        {"nativeAssInit", "()J", (void*)nativeAssInit},
        {"nativeAssAddFont", "(JLjava/lang/String;[B)V", (void*) nativeAssAddFont},
        {"nativeAssClearFont", "(J)V", (void*) nativeAssClearFont},
        {"nativeAssDeinit", "(J)V", (void*)nativeAssDeinit}
};

jlong nativeAssTrackInit(JNIEnv* env, jclass clazz, jlong ass) {
    return (jlong) ass_new_track((ASS_Library *) ass);
}

jint nativeAssTrackGetWidth(JNIEnv* env, jclass clazz, jlong track) {
    if (!track) return 0;
    return ((ASS_Track *) track)->PlayResX;
}

jobjectArray nativeAssTrackGetEvents(JNIEnv* env, jclass clazz, jlong track) {
    if (!track) return NULL;
    jclass eventClass = (*env)->FindClass(env, "io/github/peerless2012/ass/AssEvent");
    if (eventClass == NULL) {
        return NULL;
    }

    jmethodID constructor = (*env)->GetMethodID(env, eventClass, "<init>", "(JJIIILjava/lang/String;IIILjava/lang/String;Ljava/lang/String;)V");
    if (constructor == NULL) {
        return NULL;
    }
    ASS_Track *assTrack = (ASS_Track *) track;

    if (assTrack->n_events <= 0) {
        return NULL;
    }

    jobjectArray eventArray = (*env)->NewObjectArray(env, assTrack->n_events, eventClass, NULL);
    if (eventArray == NULL) {
        return NULL;
    }
    for (int i = 0; i < assTrack->n_events; ++i) {
        ASS_Event assEvent = assTrack->events[i];
        jstring name = (*env)->NewStringUTF(env, assEvent.Name ? assEvent.Name : "");
        jstring effect = (*env)->NewStringUTF(env, assEvent.Effect ? assEvent.Effect : "");
        jstring text = (*env)->NewStringUTF(env, assEvent.Text ? assEvent.Text : "");

        jobject javaEvent = (*env)->NewObject(env, eventClass, constructor,
                                              (jlong) assEvent.Start,
                                              (jlong) assEvent.Duration,
                                              (jint) assEvent.ReadOrder,
                                              (jint) assEvent.Layer,
                                              (jint) assEvent.Style,
                                              name,
                                              (jint) assEvent.MarginL,
                                              (jint) assEvent.MarginR,
                                              (jint) assEvent.MarginV,
                                              effect,
                                              text);

        (*env)->DeleteLocalRef(env, name);
        (*env)->DeleteLocalRef(env, effect);
        (*env)->DeleteLocalRef(env, text);

        (*env)->SetObjectArrayElement(env, eventArray, i, javaEvent);
        (*env)->DeleteLocalRef(env, javaEvent);
    }
    return eventArray;
}

void nativeAssTrackClearEvents(JNIEnv* env, jclass clazz, jlong track) {
    if (!track) return;
    ASS_Track* tr = (ASS_Track *) track;
    for (int i = 0; i < tr->n_events; i++) {
        ass_free_event(tr, i);
    }
    tr->n_events = 0;
}

jint nativeAssTrackGetHeight(JNIEnv* env, jclass clazz, jlong track) {
    if (!track) return 0;
    return ((ASS_Track *) track)->PlayResY;
}

void nativeAssTrackReadBuffer(JNIEnv* env, jclass clazz, jlong track, jbyteArray buffer, jint offset, jint length, jboolean dropAnimations) {
    if (!track) return;
    jboolean isCopy;
    jbyte* elements = (*env)->GetByteArrayElements(env, buffer, &isCopy);
    if (elements == NULL) {
        return;
    }
    int firstEvent = ((ASS_Track *) track)->n_events;
    ass_process_data((ASS_Track *) track, elements + offset, length);
    if (dropAnimations) assDropAnimations((ASS_Track *) track, firstEvent);
    (*env)->ReleaseByteArrayElements(env, buffer, elements, 0);
}

void nativeAssTrackReadChunk(JNIEnv* env, jclass clazz, jlong track, jlong start, jlong duration, jbyteArray buffer, jint offset, jint length, jboolean dropAnimations) {
    if (!track) return;
    jboolean isCopy;
    jbyte* elements = (*env)->GetByteArrayElements(env, buffer, &isCopy);
    if (elements == NULL) {
        return;
    }
    int firstEvent = ((ASS_Track *) track)->n_events;
    ass_process_chunk((ASS_Track *) track, elements + offset, length, start, duration);
    if (dropAnimations) assDropAnimations((ASS_Track *) track, firstEvent);
    (*env)->ReleaseByteArrayElements(env, buffer, elements, 0);
}

void nativeAssTrackDeinit(JNIEnv* env, jclass clazz, jlong track) {
    if (!track) return;
    ass_free_track((ASS_Track *) track);
}


static JNINativeMethod trackMethodTable[] = {
        {"nativeAssTrackInit", "(J)J", (void*)nativeAssTrackInit},
        {"nativeAssTrackGetWidth", "(J)I", (void*) nativeAssTrackGetWidth},
        {"nativeAssTrackGetHeight", "(J)I", (void*) nativeAssTrackGetHeight},
        {"nativeAssTrackGetEvents", "(J)[Lio/github/peerless2012/ass/AssEvent;", (void*) nativeAssTrackGetEvents},
        {"nativeAssTrackClearEvents", "(J)V", (void*) nativeAssTrackClearEvents},
        {"nativeAssTrackReadBuffer", "(J[BIIZ)V", (void*)nativeAssTrackReadBuffer},
        {"nativeAssTrackReadChunk", "(JJJ[BIIZ)V", (void*)nativeAssTrackReadChunk},
        {"nativeAssTrackDeinit", "(J)V", (void*)nativeAssTrackDeinit}
};

jlong nativeAssRenderInit(JNIEnv* env, jclass clazz, jlong ass) {
    ASS_Renderer *assRenderer = ass_renderer_init((ASS_Library *) ass);
    ass_set_fonts(assRenderer, NULL, "sans-serif", ASS_FONTPROVIDER_FONTCONFIG, NULL, 1);
    return (jlong) assRenderer;
}

void nativeAssRenderSetFontScale(JNIEnv* env, jclass clazz, jlong render, jfloat scale) {
    if (!render) return;
    ass_set_font_scale((ASS_Renderer *) render, scale);
}

void nativeAssRenderSetCacheLimit(JNIEnv* env, jclass clazz, jlong render, jint glyphMax, jint bitmapMaxSize) {
    if (!render) return;
    ass_set_cache_limits((ASS_Renderer *) render, glyphMax, bitmapMaxSize);
}

void nativeAssRenderSetFrameSize(JNIEnv* env, jclass clazz, jlong render, jint width, jint height) {
    if (!render) return;
    ass_set_frame_size((ASS_Renderer *) render, width, height);
}

void nativeAssRenderSetStorageSize(JNIEnv* env, jclass clazz, jlong render, jint width, jint height) {
    if (!render) return;
    ass_set_storage_size((ASS_Renderer *) render, width, height);
}

jobject createBitmap(JNIEnv* env, const ASS_Image* image, uint32_t color) {
    jclass bitmapConfigClass = (*env)->FindClass(env, "android/graphics/Bitmap$Config");
    jfieldID argb8888FieldID = (*env)->GetStaticFieldID(env, bitmapConfigClass, "ARGB_8888", "Landroid/graphics/Bitmap$Config;");
    jobject argb8888 = (*env)->GetStaticObjectField(env, bitmapConfigClass, argb8888FieldID);

    jclass bitmapClass = (*env)->FindClass(env, "android/graphics/Bitmap");
    jmethodID createBitmapMethodID = (*env)->GetStaticMethodID(env,
                                                               bitmapClass, "createBitmap", "(IILandroid/graphics/Bitmap$Config;)Landroid/graphics/Bitmap;");
    jobject bitmap = (*env)->CallStaticObjectMethod(env,
                                                    bitmapClass, createBitmapMethodID, image->w, image->h, argb8888);

    void* bitmapPixels;
    AndroidBitmap_lockPixels(env, bitmap, &bitmapPixels);
    AndroidBitmapInfo info;
    if (AndroidBitmap_getInfo(env, bitmap, &info) < 0) {
        AndroidBitmap_unlockPixels(env, bitmap);
        return NULL;
    }

    int stride = image->stride;
    unsigned int r = (color >> 24) & 0xFF;
    unsigned int g = (color >> 16) & 0xFF;
    unsigned int b = (color >> 8) & 0xFF;
    unsigned int opacity = 0xFF - color & 0xFF;
    for (int y = 0; y < image->h; ++y) {
        uint32_t *line = (uint32_t *)((char *)bitmapPixels + (y) * info.stride);
        for (int x = 0; x < image->w; ++x) {
            unsigned alpha = image->bitmap[y * stride + x];
            if (alpha > 0) {
                unsigned int a = (opacity * alpha) / 255;
                // premultiplied alpha
                float pm = a / 255.0f;
                // ABGR
                line[x] = a << 24 | ((unsigned int) (b * pm) << 16) | ((unsigned int) (g * pm) << 8) | (unsigned int) (r * pm);
            } else {
                line[x] = 0;
            }
        }
    }
    AndroidBitmap_unlockPixels(env, bitmap);

    return bitmap;
}

jobject createAlphaBitmap(JNIEnv* env, const ASS_Image* image) {
    jclass bitmapConfigClass = (*env)->FindClass(env, "android/graphics/Bitmap$Config");
    jfieldID alpha8FieldId = (*env)->GetStaticFieldID(env, bitmapConfigClass, "ALPHA_8", "Landroid/graphics/Bitmap$Config;");
    jobject alpha8 = (*env)->GetStaticObjectField(env, bitmapConfigClass, alpha8FieldId);

    jclass bitmapClass = (*env)->FindClass(env, "android/graphics/Bitmap");
    jmethodID createBitmapMethodID = (*env)->GetStaticMethodID(env,
                                                               bitmapClass, "createBitmap", "(IILandroid/graphics/Bitmap$Config;)Landroid/graphics/Bitmap;");
    jobject bitmap = (*env)->CallStaticObjectMethod(env,
                                                    bitmapClass, createBitmapMethodID, image->w, image->h, alpha8);

    void* bitmapPixels;
    AndroidBitmap_lockPixels(env, bitmap, &bitmapPixels);
    AndroidBitmapInfo info;
    if (AndroidBitmap_getInfo(env, bitmap, &info) < 0) {
        AndroidBitmap_unlockPixels(env, bitmap);
        return NULL;
    }

    if (info.stride == image->stride) {
        memcpy(bitmapPixels, image->bitmap, info.stride * info.height);
    } else {
        for (int y = 0; y < image->h; ++y) {
            char *dst = (char *) bitmapPixels + y * info.stride;
            char *src = (char *) image->bitmap + y * image->stride;
            memcpy(dst, src, image->w);
        }
    }
    AndroidBitmap_unlockPixels(env, bitmap);

    return bitmap;
}

jint createTexture(JNIEnv* env, const ASS_Image* image) {
    GLuint texture;
    glGenTextures(1, &texture);
    if (texture <= 0) return 0;
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_UNPACK_ROW_LENGTH_EXT, image->stride);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, image->w, image->h, 0, GL_ALPHA, GL_UNSIGNED_BYTE, image->bitmap);
    glPixelStorei(GL_UNPACK_ROW_LENGTH_EXT, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    return texture;
}

// An AssRender's color mangling, and what it was set up for: it's set up again only when they change.
typedef struct {
    bool initialized;
    ASS_YCbCrMatrix ycbcrMatrix;
    AssVideoColorSpace videoColorSpace;
    AssColorMangle mangle;
} RenderColorMangle;

jlong nativeAssRenderColorMangleInit(JNIEnv* env, jclass clazz) {
    return (jlong) calloc(1, sizeof(RenderColorMangle));
}

void nativeAssRenderColorMangleRelease(JNIEnv* env, jclass clazz, jlong colorMangle) {
    free((RenderColorMangle *) colorMangle);
}

static int count_ass_images(ASS_Image *images) {
    int count = 0;
    for (ASS_Image *img = images; img != NULL; img = img->next) {
        count++;
    }
    return count;
}

jobject nativeAssRenderFrame(JNIEnv* env, jclass clazz, jlong render, jlong track, jlong time, jint type,
    jint videoColorSpace, jlong colorMangle) {
    if (!render || !track || !colorMangle) return NULL;
    int changed;
    ASS_Image *image = ass_render_frame((ASS_Renderer *) render, (ASS_Track *) track, time, &changed);
    if (image == NULL) {
        return NULL;
    }
    // The images carry the mangled colors, so they're sent again when the mangling changes.
    RenderColorMangle *state = (RenderColorMangle *) colorMangle;
    const ASS_YCbCrMatrix ycbcrMatrix = ((ASS_Track *) track)->YCbCrMatrix;
    if (!state->initialized || ycbcrMatrix != state->ycbcrMatrix
        || (AssVideoColorSpace) videoColorSpace != state->videoColorSpace) {
        state->initialized = true;
        state->ycbcrMatrix = ycbcrMatrix;
        state->videoColorSpace = (AssVideoColorSpace) videoColorSpace;
        state->mangle = assColorMangleInit(ycbcrMatrix, (AssVideoColorSpace) videoColorSpace);
        changed = 2;
    }
    jclass assFrameClass = (*env)->FindClass(env, "io/github/peerless2012/ass/AssFrame");
    jmethodID assFrameConstructor = (*env)->GetMethodID(env, assFrameClass, "<init>", "([Lio/github/peerless2012/ass/AssTex;I)V");

    if (changed == 0) {
        jobject res = (*env)->NewObject(env, assFrameClass, assFrameConstructor, NULL, changed);
        return res;
    }

    int size = count_ass_images(image);
    jclass assTexClass = (*env)->FindClass(env, "io/github/peerless2012/ass/AssTex");
    jmethodID assTexConstructor = (*env)->GetMethodID(env, assTexClass, "<init>", "(IIIIILandroid/graphics/Bitmap;I)V");

    jobjectArray assTexArr = (*env)->NewObjectArray(env, size, assTexClass, NULL);
    if (assTexArr == NULL) {
        return NULL;
    }

    int index = 0;
    for (ASS_Image *img = image; img != NULL; img = img->next) {
        const uint32_t mangledColor = assColorMangle(&state->mangle, img->color);
        jobject bitmap = NULL;
        jint tex = 0;
        if (img->w > 0 && img->h > 0) {
            if (type == 0) {
                bitmap = createBitmap(env, img, mangledColor);
            } else if (type == 1) {
                bitmap = createAlphaBitmap(env, img);
            } else if (type == 2) {
               tex = createTexture(env, img);
            }
        }
        int32_t color = (int32_t) mangledColor;
        jobject assTexObject = (*env)->NewObject(env, assTexClass, assTexConstructor, img->dst_x, img->dst_y, img->w, img->h, color, bitmap, tex);
        (*env)->SetObjectArrayElement(env, assTexArr, index, assTexObject);
        (*env)->DeleteLocalRef(env, assTexObject);
        if (bitmap != NULL) {
            (*env)->DeleteLocalRef(env, bitmap);
        }
        index++;
    }

    return (*env)->NewObject(env, assFrameClass, assFrameConstructor, assTexArr, changed);
}

void nativeAssRenderDeinit(JNIEnv* env, jclass clazz, jlong render) {
    if (render) {
        ass_renderer_done((ASS_Renderer *) render);
    }
}

jlong nativeAssOverlayDraw(JNIEnv* env, jclass clazz, jlong overlay, jlong render, jlong track,
    jint fbo, jint frameWidth, jint frameHeight, jint videoColorSpace, jlong timeMs) {
    return (jlong) assOverlayDraw((AssOverlay *) overlay, (ASS_Renderer *) render, (ASS_Track *) track,
        (unsigned int) fbo, frameWidth, frameHeight, (AssVideoColorSpace) videoColorSpace, timeMs);
}

void nativeAssOverlayRelease(JNIEnv* env, jclass clazz, jlong overlay) {
    assOverlayRelease((AssOverlay *) overlay);
}

static JNINativeMethod renderMethodTable[] = {
        {"nativeAssRenderInit", "(J)J", (void*)nativeAssRenderInit},
        {"nativeAssRenderSetFontScale", "(JF)V", (void*)nativeAssRenderSetFontScale},
        {"nativeAssRenderSetCacheLimit", "(JII)V", (void*)nativeAssRenderSetCacheLimit},
        {"nativeAssRenderSetStorageSize", "(JII)V", (void*) nativeAssRenderSetStorageSize},
        {"nativeAssRenderSetFrameSize", "(JII)V", (void*)nativeAssRenderSetFrameSize},
        {"nativeAssRenderFrame", "(JJJIIJ)Lio/github/peerless2012/ass/AssFrame;", (void*) nativeAssRenderFrame},
        {"nativeAssRenderColorMangleInit", "()J", (void*) nativeAssRenderColorMangleInit},
        {"nativeAssRenderColorMangleRelease", "(J)V", (void*) nativeAssRenderColorMangleRelease},
        {"nativeAssRenderDeinit", "(J)V", (void*)nativeAssRenderDeinit},
        {"nativeAssOverlayDraw", "(JJJIIIIJ)J", (void*) nativeAssOverlayDraw},
        {"nativeAssOverlayRelease", "(J)V", (void*) nativeAssOverlayRelease},
};
JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM *vm, void *reserved) {
    JNIEnv *env = NULL;
    jint result = -1;

    if ((*vm)->GetEnv(vm, (void **) &env, JNI_VERSION_1_4) != JNI_OK) {
        return -1;
    }
    jclass clazz = (*env)->FindClass(env, "io/github/peerless2012/ass/Ass");
    if (clazz == NULL) {
        return -1;
    }

    if ((*env)->RegisterNatives(env, clazz, method_table, sizeof(method_table) / sizeof(method_table[0])) < 0) {
        return -1;
    }

    clazz = (*env)->FindClass(env, "io/github/peerless2012/ass/AssTrack");
    if (clazz == NULL) {
        return -1;
    }

    if ((*env)->RegisterNatives(env, clazz, trackMethodTable, sizeof(trackMethodTable) / sizeof(trackMethodTable[0])) < 0) {
        return -1;
    }

    clazz = (*env)->FindClass(env, "io/github/peerless2012/ass/AssRender");
    if (clazz == NULL) {
        return -1;
    }

    if ((*env)->RegisterNatives(env, clazz, renderMethodTable, sizeof(renderMethodTable) / sizeof(renderMethodTable[0])) < 0) {
        return -1;
    }

    result = JNI_VERSION_1_6;
    return result;
}