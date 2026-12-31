// The system's window for sharing a file on Android (.claude/docs/platform.md "Sharing a file"): opened by the
// application's Java part (FlankerActivity.shareFile), which gives the file's address to whom the person chooses.
#include <SDL3/SDL.h>

#if defined(SDL_PLATFORM_ANDROID)

#include <jni.h>

#include <string>

namespace reborn::platform
{

bool shareAndroidFile(const char* path, const char* title, std::string& error)
{
    error = "the application's Java part has no window for it";

    JNIEnv* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    const jobject activity = static_cast<jobject>(SDL_GetAndroidActivity());

    if (env == nullptr || activity == nullptr || env->PushLocalFrame(8) != 0)
    {
        return false;
    }

    bool shown = false;
    const jmethodID share =
        env->GetMethodID(env->GetObjectClass(activity), "shareFile", "(Ljava/lang/String;Ljava/lang/String;)Z");

    if (share != nullptr)
    {
        shown = env->CallBooleanMethod(activity, share, env->NewStringUTF(path), env->NewStringUTF(title)) == JNI_TRUE;
        error = shown ? "" : "the file is not there";
    }

    if (env->ExceptionCheck() == JNI_TRUE) // not left for the next call
    {
        env->ExceptionDescribe(); // the system's log
        env->ExceptionClear();
        shown = false;
    }

    env->PopLocalFrame(nullptr);
    env->DeleteLocalRef(activity);

    return shown;
}

} // namespace reborn::platform

#endif
