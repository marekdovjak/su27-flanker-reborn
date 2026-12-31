// Files another application gives this one on Android (.claude/docs/platform.md "A file given by the system"): read by
// the application's Java part (GivenFiles.java), taken from there when the program asks.
#include <SDL3/SDL.h>

#if defined(SDL_PLATFORM_ANDROID)

#include "platform/sdl/GivenFiles.h"

#include <jni.h>

#include <array>

namespace reborn::platform
{

namespace
{
template <typename Bytes>
void copyBytes(JNIEnv* env, jobject from, Bytes& to)
{
    const jbyteArray bytes = static_cast<jbyteArray>(from);

    to.resize(bytes != nullptr ? static_cast<size_t>(env->GetArrayLength(bytes)) : 0);

    if (!to.empty())
    {
        env->GetByteArrayRegion(bytes, 0, static_cast<jsize>(to.size()), reinterpret_cast<jbyte*>(to.data()));
    }
}
} // namespace

// FlankerActivity.nextGivenFile: null, or the name, the reason and the bytes, then the state and the count.
bool takeAndroidFile(HeldFile& file)
{
    JNIEnv* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    const jobject activity = static_cast<jobject>(SDL_GetAndroidActivity());

    if (env == nullptr || activity == nullptr || env->PushLocalFrame(8) != 0)
    {
        return false;
    }

    // Asked for at every turn of the menu: looked up once.
    static const jmethodID next =
        env->GetMethodID(env->GetObjectClass(activity), "nextGivenFile", "()[Ljava/lang/Object;");
    const jobjectArray parts =
        next != nullptr ? static_cast<jobjectArray>(env->CallObjectMethod(activity, next)) : nullptr;
    bool any = false;

    if (env->ExceptionCheck() == JNI_TRUE) // not left for the next call
    {
        env->ExceptionDescribe(); // the system's log
        env->ExceptionClear();
    }
    else if (parts != nullptr)
    {
        copyBytes(env, env->GetObjectArrayElement(parts, 0), file.name);
        copyBytes(env, env->GetObjectArrayElement(parts, 1), file.error);
        copyBytes(env, env->GetObjectArrayElement(parts, 2), file.bytes);

        std::array<jint, 2> numbers{};

        env->GetIntArrayRegion(static_cast<jintArray>(env->GetObjectArrayElement(parts, 3)), 0, 2, numbers.data());
        file.dropped = false;
        file.state = static_cast<GivenState>(numbers[0]);
        file.count = static_cast<uint32_t>(numbers[1]);
        any = true;
    }

    env->PopLocalFrame(nullptr);
    env->DeleteLocalRef(activity);

    return any;
}

} // namespace reborn::platform

#endif
