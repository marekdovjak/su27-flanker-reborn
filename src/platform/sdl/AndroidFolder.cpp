// A folder of another program's copied into this one's own on Android (.claude/docs/platform.md "The dialogs"): the
// window, the copy and its progress are the application's Java part (FlankerActivity, FolderCopy.java); here it is
// started and waited for.
#include "platform/Platform.h"

#include <SDL3/SDL.h>

#if defined(SDL_PLATFORM_ANDROID)

#include <jni.h>

#include <string>

namespace reborn::platform
{

namespace
{
// FolderCopy.java's states.
constexpr jint kRuns = 0;
constexpr jint kDone = 1;
constexpr jint kCancelled = 2;

// An exception of Java's not left for the next call: true when there was one.
bool thrown(JNIEnv* env)
{
    const bool any = env->ExceptionCheck() == JNI_TRUE;

    if (any)
    {
        env->ExceptionDescribe(); // the system's log
        env->ExceptionClear();
    }

    return any;
}
} // namespace

bool copiesFolders()
{
    return true;
}

DialogPath copyFolder(const char* title, const char* to, std::span<const char* const> needed)
{
    static std::string path;

    path = to;

    JNIEnv* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    const jobject activity = static_cast<jobject>(SDL_GetAndroidActivity());

    if (env == nullptr || activity == nullptr || env->PushLocalFrame(static_cast<jint>(needed.size()) + 16) != 0)
    {
        SDL_SetError("The system's window cannot be asked for");
        return {DialogAnswer::Failed, ""};
    }

    const jclass type = env->GetObjectClass(activity);
    const jmethodID start =
        env->GetMethodID(type, "startFolderCopy", "(Ljava/lang/String;Ljava/lang/String;[Ljava/lang/String;)V");
    const jmethodID state = start != nullptr ? env->GetMethodID(type, "folderCopyState", "()I") : nullptr;
    const jmethodID error =
        state != nullptr ? env->GetMethodID(type, "folderCopyError", "()Ljava/lang/String;") : nullptr;
    jint is = kRuns;
    std::string reason = "The application's Java part has no copy of a folder";

    if (error != nullptr)
    {
        const jobjectArray names =
            env->NewObjectArray(static_cast<jsize>(needed.size()), env->FindClass("java/lang/String"), nullptr);

        for (size_t i = 0; i < needed.size(); ++i)
        {
            env->SetObjectArrayElement(names, static_cast<jsize>(i), env->NewStringUTF(needed[i]));
        }

        env->CallVoidMethod(activity, start, env->NewStringUTF(title), env->NewStringUTF(to), names);

        while (is == kRuns && !thrown(env))
        {
            // The program stands in here while the system's window is over it.
            SDL_PumpEvents();

            if (SDL_HasEvent(SDL_EVENT_QUIT))
            {
                break; // its end: left for the caller's loop
            }

            SDL_Delay(20);
            is = env->CallIntMethod(activity, state);
        }

        const jstring text = static_cast<jstring>(env->CallObjectMethod(activity, error));
        const char* bytes = !thrown(env) && text != nullptr ? env->GetStringUTFChars(text, nullptr) : nullptr;

        reason = bytes != nullptr ? bytes : "";

        if (bytes != nullptr)
        {
            env->ReleaseStringUTFChars(text, bytes);
        }
    }

    thrown(env);
    env->PopLocalFrame(nullptr);
    env->DeleteLocalRef(activity);

    if (is == kDone)
    {
        return {DialogAnswer::Chosen, path.c_str()};
    }

    if (is == kCancelled || is == kRuns)
    {
        return {DialogAnswer::Cancelled, ""};
    }

    SDL_SetError("%s", reason.c_str());

    return {DialogAnswer::Failed, ""};
}

} // namespace reborn::platform

#else

namespace reborn::platform
{

bool copiesFolders()
{
    return false;
}

DialogPath copyFolder(const char* /*title*/, const char* /*to*/, std::span<const char* const> /*needed*/)
{
    SDL_SetError("This system copies no folder: it is read where it is");
    return {DialogAnswer::Failed, ""};
}

} // namespace reborn::platform

#endif
