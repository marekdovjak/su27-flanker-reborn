// video-encode: the pictures `reborn --video` writes (R, G, B, A, after its line of text) and a WAV file into an MP4
// with H.264 and AAC, by Windows' own encoders (Media Foundation). .claude/docs/video.md "The encoder".
#define NOMINMAX
#include <windows.h>

#include <codecapi.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
using Microsoft::WRL::ComPtr;

constexpr int64_t kSecond = 10000000; // Media Foundation's time: 100 ns

struct Failed
{
    std::string what;
};

void check(HRESULT result, const char* what)
{
    if (FAILED(result))
    {
        char code[16];

        std::snprintf(code, sizeof(code), "0x%08lX", static_cast<unsigned long>(result));

        throw Failed{std::string(what) + " (" + code + ")"};
    }
}

struct File
{
    explicit File(const wchar_t* path)
    {
        if (_wfopen_s(&file, path, L"rb") != 0)
        {
            file = nullptr;
        }
    }

    ~File()
    {
        if (file != nullptr)
        {
            std::fclose(file);
        }
    }

    File(const File&) = delete;
    File& operator=(const File&) = delete;
    std::FILE* file = nullptr;
};

struct Pictures
{
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t rate = 0; // pictures in `per` seconds
    uint32_t per = 1;
};

Pictures readHead(std::FILE* file)
{
    char line[128];
    Pictures head;

    if (std::fgets(line, sizeof(line), file) == nullptr ||
        sscanf_s(line, "reborn-video 1 %u %u %u/%u", &head.width, &head.height, &head.rate, &head.per) != 4 ||
        head.width == 0 || head.height == 0 || head.width > 8192 || head.height > 8192 || head.rate == 0 ||
        head.per == 0)
    {
        throw Failed{"the pictures' file does not start with its line"};
    }

    if (head.width % 2 != 0 || head.height % 2 != 0)
    {
        throw Failed{"the encoder needs an even width and height"};
    }

    return head;
}

struct Sound
{
    uint32_t rate = 0;
    std::vector<int16_t> samples;
};

// A WAV file as reborn writes it: one channel, 16 bits.
Sound readSound(const wchar_t* path)
{
    File file(path);
    uint8_t head[44];

    if (file.file == nullptr || std::fread(head, 1, sizeof(head), file.file) != sizeof(head) ||
        std::memcmp(head, "RIFF", 4) != 0 || std::memcmp(head + 36, "data", 4) != 0 || head[22] != 1 || head[34] != 16)
    {
        throw Failed{"the sound is no WAV file of one channel and 16 bits"};
    }

    Sound sound;
    uint32_t bytes = 0;

    std::memcpy(&sound.rate, head + 24, 4);
    std::memcpy(&bytes, head + 40, 4);

    if (sound.rate != 48000 && sound.rate != 44100)
    {
        throw Failed{"the encoder takes the sound at 44,100 or 48,000 samples a second"};
    }

    sound.samples.resize(bytes / 2);

    if (std::fread(sound.samples.data(), 2, sound.samples.size(), file.file) != sound.samples.size())
    {
        throw Failed{"the sound's file ends early"};
    }

    return sound;
}

// R, G, B, A to NV12, BT.709, the limited range (what players take for a picture this size and larger).
void toNv12(const uint8_t* rgba, uint32_t width, uint32_t height, uint8_t* out)
{
    uint8_t* luma = out;
    uint8_t* chroma = out + static_cast<size_t>(width) * height;
    const size_t row = static_cast<size_t>(width) * 4;

    for (size_t i = 0; i < static_cast<size_t>(width) * height; ++i)
    {
        const uint8_t* p = rgba + 4 * i;

        luma[i] = static_cast<uint8_t>((11966 * p[0] + 40254 * p[1] + 4064 * p[2] + (16 << 16) + 32768) >> 16);
    }

    for (uint32_t y = 0; y < height; y += 2)
    {
        for (uint32_t x = 0; x < width; x += 2)
        {
            const uint8_t* p = rgba + y * row + 4 * static_cast<size_t>(x);
            const int r = p[0] + p[4] + p[row] + p[row + 4];
            const int g = p[1] + p[5] + p[row + 1] + p[row + 5];
            const int b = p[2] + p[6] + p[row + 2] + p[row + 6];

            *chroma++ = static_cast<uint8_t>((-6596 * r - 22189 * g + 28784 * b + (128 << 18) + 131072) >> 18);
            *chroma++ = static_cast<uint8_t>((28784 * r - 26145 * g - 2639 * b + (128 << 18) + 131072) >> 18);
        }
    }
}

ComPtr<IMFSample> sampleOf(const void* bytes, size_t size, int64_t time, int64_t duration)
{
    ComPtr<IMFMediaBuffer> buffer;
    ComPtr<IMFSample> sample;
    BYTE* to = nullptr;

    check(MFCreateMemoryBuffer(static_cast<DWORD>(size), &buffer), "a buffer");
    check(buffer->Lock(&to, nullptr, nullptr), "a buffer's memory");
    std::memcpy(to, bytes, size);
    buffer->Unlock();
    check(buffer->SetCurrentLength(static_cast<DWORD>(size)), "a buffer's length");
    check(MFCreateSample(&sample), "a sample");
    check(sample->AddBuffer(buffer.Get()), "a sample's buffer");
    check(sample->SetSampleTime(time), "a sample's time");
    check(sample->SetSampleDuration(duration), "a sample's duration");

    return sample;
}

void videoType(IMFMediaType* type, const GUID& kind, const Pictures& head)
{
    check(type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video), "the type");
    check(type->SetGUID(MF_MT_SUBTYPE, kind), "the type");
    check(MFSetAttributeSize(type, MF_MT_FRAME_SIZE, head.width, head.height), "the size");
    check(MFSetAttributeRatio(type, MF_MT_FRAME_RATE, head.rate, head.per), "the rate");
    check(MFSetAttributeRatio(type, MF_MT_PIXEL_ASPECT_RATIO, 1, 1), "the pixels' shape");
    check(type->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive), "the type");
    check(type->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709), "the colours");
    check(type->SetUINT32(MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709), "the colours");
    check(type->SetUINT32(MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709), "the colours");
    check(type->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235), "the colours");
}

void encode(const wchar_t* out, const wchar_t* picturesPath, const wchar_t* soundPath, uint32_t bitsPerSecond)
{
    File file(picturesPath);

    if (file.file == nullptr)
    {
        throw Failed{"the pictures' file cannot be opened"};
    }

    const Pictures head = readHead(file.file);
    const Sound sound = readSound(soundPath);

    ComPtr<IMFAttributes> settings;

    check(MFCreateAttributes(&settings, 2), "the settings");
    check(settings->SetGUID(MF_TRANSCODE_CONTAINERTYPE, MFTranscodeContainerType_MPEG4), "the container");
    check(settings->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE), "the settings");

    ComPtr<IMFSinkWriter> writer;

    check(MFCreateSinkWriterFromURL(out, nullptr, settings.Get(), &writer), "the file cannot be made");

    DWORD videoStream = 0;
    DWORD soundStream = 0;
    ComPtr<IMFMediaType> type;

    check(MFCreateMediaType(&type), "the type");
    videoType(type.Get(), MFVideoFormat_H264, head);
    check(type->SetUINT32(MF_MT_AVG_BITRATE, bitsPerSecond), "the bit rate");
    check(type->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_High), "the profile");
    check(writer->AddStream(type.Get(), &videoStream), "the H.264 stream");
    type.Reset();
    check(MFCreateMediaType(&type), "the type");
    videoType(type.Get(), MFVideoFormat_NV12, head);
    check(type->SetUINT32(MF_MT_DEFAULT_STRIDE, head.width), "the rows");
    check(writer->SetInputMediaType(videoStream, type.Get(), nullptr), "no H.264 encoder takes these pictures");

    const auto soundType = [&](const GUID& kind, uint32_t bytesPerSecond, uint32_t block)
    {
        type.Reset();
        check(MFCreateMediaType(&type), "the type");
        check(type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio), "the type");
        check(type->SetGUID(MF_MT_SUBTYPE, kind), "the type");
        check(type->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, sound.rate), "the type");
        check(type->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 2), "the type");
        check(type->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16), "the type");
        check(type->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, bytesPerSecond), "the type");
        check(type->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, block), "the type");
    };

    soundType(MFAudioFormat_AAC, 24000, 1);
    check(writer->AddStream(type.Get(), &soundStream), "the AAC stream");
    soundType(MFAudioFormat_PCM, sound.rate * 4, 4);
    check(writer->SetInputMediaType(soundStream, type.Get(), nullptr), "no AAC encoder takes this sound");
    check(writer->BeginWriting(), "the writing");

    const size_t pixels = static_cast<size_t>(head.width) * head.height;
    std::vector<uint8_t> rgba(pixels * 4);
    std::vector<uint8_t> nv12(pixels * 3 / 2);
    std::vector<int16_t> both;
    uint64_t pictures = 0;
    size_t heard = 0;

    const auto soundTo = [&](size_t end)
    {
        end = end < sound.samples.size() ? end : sound.samples.size();

        if (end <= heard)
        {
            return;
        }

        both.clear();

        for (size_t i = heard; i < end; ++i)
        {
            both.push_back(sound.samples[i]);
            both.push_back(sound.samples[i]);
        }

        const int64_t time = static_cast<int64_t>(heard) * kSecond / sound.rate;
        const int64_t until = static_cast<int64_t>(end) * kSecond / sound.rate;

        check(writer->WriteSample(soundStream, sampleOf(both.data(), both.size() * 2, time, until - time).Get()),
              "the sound");
        heard = end;
    };

    const auto timeOf = [&](uint64_t picture)
    { return static_cast<int64_t>(picture * static_cast<uint64_t>(kSecond) * head.per / head.rate); };

    while (std::fread(rgba.data(), 1, rgba.size(), file.file) == rgba.size())
    {
        toNv12(rgba.data(), head.width, head.height, nv12.data());

        const int64_t time = timeOf(pictures);
        const int64_t until = timeOf(pictures + 1);

        check(writer->WriteSample(videoStream, sampleOf(nv12.data(), nv12.size(), time, until - time).Get()),
              "a picture");
        ++pictures;
        soundTo(static_cast<size_t>(pictures * sound.rate * head.per / head.rate));
    }

    check(writer->Finalize(), "the file's end");
    std::printf("%llu pictures of %u x %u, %.3f s; %.3f s of sound, %.3f s given\n",
                static_cast<unsigned long long>(pictures), head.width, head.height,
                static_cast<double>(timeOf(pictures)) / kSecond, static_cast<double>(heard) / sound.rate,
                static_cast<double>(sound.samples.size()) / sound.rate);
}
} // namespace

int wmain(int argc, wchar_t** argv)
{
    if (argc != 5 || _wtoi(argv[4]) < 100 || _wtoi(argv[4]) > 200000)
    {
        std::fputs("Usage: video-encode <out.mp4> <pictures> <sound.wav> <kbit/s, 100 to 200000>\n", stderr);
        return 2;
    }

    int code = 0;

    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)) || FAILED(MFStartup(MF_VERSION)))
    {
        std::fputs("Media Foundation cannot be started\n", stderr);
        return 1;
    }

    try
    {
        encode(argv[1], argv[2], argv[3], static_cast<uint32_t>(_wtoi(argv[4])) * 1000);
    }
    catch (const Failed& failed)
    {
        std::fprintf(stderr, "Cannot encode: %s\n", failed.what.c_str());
        code = 1;
    }

    MFShutdown();
    CoUninitialize();

    return code;
}
