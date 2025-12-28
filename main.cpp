#include <cassert>
#include <format>
#include <Windows.h>

#define DR_WAV_IMPLEMENTATION
#include "dr_wav.h"

int main() {
    const wchar_t* musicFilePath = L"https://music.youtube.com/watch?v=[URL]";

    const wchar_t* resDirPath = L"./res";
    const wchar_t* downloadedPath = L"./res/downloaded.wav";
    const wchar_t* convertedPath = L"./res/converted.wav";
    const wchar_t* processedPath = L"./res/processed.wav";

    const float kMid = 1;
    const float kSide = 1;
    const bool swapChannels = false;

    if (_wmkdir(resDirPath)) {
        printf("\nINFO: Folder ./res already exists\n");
    }

    // Download audio from YouTube
    int status = _wsystem(std::format(L"yt-dlp -q --no-warnings --force-overwrites -x --audio-format wav \"{}\" -o {}", musicFilePath, downloadedPath).c_str());

    if (status != 0) {
        printf("\nERROR: Cannot download audio file\n");
        return 1;
    }

    // Convert audio file
    status = _wsystem(std::format(L"ffmpeg -y -loglevel error -i \"{}\" -ar 44100 -acodec pcm_s16le -ac 2 {}", downloadedPath, convertedPath).c_str());

    if (status != 0) {
        printf("\nERROR: Cannot convert audio file\n");
        return 1;
    }

    system("taskkill /IM mpc-hc64.exe 1>nul 2>nul");

    uint32_t channels;
    uint32_t sampleRate;
    drwav_uint64 framesCount;
    drwav_int16* pSampleData = drwav_open_file_and_read_pcm_frames_s16("./res/converted.wav", &channels, &sampleRate, &framesCount, nullptr);

    if (pSampleData == nullptr) {
        printf("\nERROR: Cannot open audio file\n");
        return 1;
    }

    const uint8_t bytesPerSample = sizeof(*pSampleData);
    uint64_t framesSize = framesCount * bytesPerSample;

    printf("\nChannels: %d\n", channels);
    printf("Sample rate: %d\n", sampleRate);
    printf("Frames count: %llu\n", framesCount);
    printf("Frames size: %llu\n", framesSize);

    for (int i = 0; i < framesSize; i++) {
        // Split channels
        int L = pSampleData[i % 2 != 0 ? i : i + 1];
        int R = pSampleData[i % 2 == 0 ? i : i + 1];

        // Get M/S and amplify
        int mid = (int)((L + R) * kMid);
        int side = (int)((L - R) * kSide);

        // Construct L/R from M/S
        int msL = (mid + side) / 2;
        int msR = (mid - side) / 2;

        // Invert phase
        if (kMid == 0) {
            msR *= -1;
        }

        // Swap channels
        int signal;
        if (i % 2 != 0) {
            signal = !swapChannels ? msL : msR;
        }
        else {
            signal = !swapChannels ? msR : msL;
        }

        // Limit distortion
        if (signal > INT16_MAX) {
            signal = INT16_MAX;
        }
        else if (signal < INT16_MIN) {
            signal = INT16_MIN;
        }

        // Check output signal correctness
        if (kMid == 1 && kSide == 1 && !swapChannels) {
            if (i == 0) {
                printf("\nINFO: Checking output signal correctness\n");
            }

            assert(pSampleData[i] == (drwav_int16)signal);
        }

        // Save output signal
        pSampleData[i] = (drwav_int16)signal;
    }

    drwav wav;
    drwav_data_format format = {
        .container = drwav_container_riff,
        .format = DR_WAVE_FORMAT_PCM,
        .channels = channels,
        .sampleRate = sampleRate,
        .bitsPerSample = bytesPerSample * 8,
    };

    drwav_init_file_write_w(&wav, processedPath, &format, nullptr);
    drwav_write_pcm_frames_le(&wav, framesCount, pSampleData);
    drwav_uninit(&wav);
    drwav_free(pSampleData, nullptr);

    _wsystem(std::format(L"start {}", processedPath).c_str());
}
