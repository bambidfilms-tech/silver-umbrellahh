#pragma once

#include <aaudio/AAudio.h>
#include <android/log.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstring>
#include "network.h"

class VoiceChat {
    struct Playback {
        uint32_t playerId = 0;
        uint16_t count = 0;
        uint16_t position = 0;
        int16_t samples[480]{};
    };

    LanClient* network = nullptr;
    AAudioStream* input = nullptr;
    AAudioStream* output = nullptr;
    std::atomic<bool> active{false};
    int16_t packet[480]{};
    uint16_t packetCount = 0;
    int16_t pendingSample = 0;
    bool hasPendingSample = false;
    std::array<Playback, 8> playback{};
    bool outputPhase = false;

    static aaudio_data_callback_result_t captureCallback(
        AAudioStream*, void* user, void* data, int32_t frames) {
        return static_cast<VoiceChat*>(user)->capture(
            static_cast<const int16_t*>(data), frames);
    }

    static aaudio_data_callback_result_t playbackCallback(
        AAudioStream*, void* user, void* data, int32_t frames) {
        return static_cast<VoiceChat*>(user)->play(
            static_cast<float*>(data), frames);
    }

    aaudio_data_callback_result_t capture(const int16_t* inputSamples, int32_t frames) {
        if (!active.load(std::memory_order_relaxed) || !network) {
            return AAUDIO_CALLBACK_RESULT_CONTINUE;
        }
        for (int32_t i = 0; i < frames; ++i) {
            if (!hasPendingSample) {
                pendingSample = inputSamples[i];
                hasPendingSample = true;
                continue;
            }
            packet[packetCount++] = static_cast<int16_t>(
                (static_cast<int32_t>(pendingSample) + inputSamples[i]) / 2);
            hasPendingSample = false;
            if (packetCount == 480) {
                network->sendVoice(packet);
                packetCount = 0;
            }
        }
        return AAUDIO_CALLBACK_RESULT_CONTINUE;
    }

    Playback* findPlayback(uint32_t playerId) {
        Playback* empty = nullptr;
        for (Playback& voice : playback) {
            if (voice.count && voice.playerId == playerId) return &voice;
            if (!voice.count && !empty) empty = &voice;
        }
        return empty ? empty : &playback[playerId % playback.size()];
    }

    aaudio_data_callback_result_t play(float* outputSamples, int32_t frames) {
        std::fill(outputSamples, outputSamples + frames * 2, 0.f);
        LanVoiceFrame incoming{};
        while (network && network->receiveVoice(&incoming)) {
            if (incoming.count != 480) continue;
            Playback* voice = findPlayback(incoming.playerId);
            voice->playerId = incoming.playerId;
            voice->count = incoming.count;
            voice->position = 0;
            std::memcpy(voice->samples, incoming.samples, sizeof(voice->samples));
        }

        for (int32_t frame = 0; frame < frames; ++frame) {
            float mixed = 0.f;
            for (Playback& voice : playback) {
                if (voice.position < voice.count) {
                    mixed += voice.samples[voice.position] * (0.16f / 32768.f);
                }
            }
            mixed = std::clamp(mixed, -0.8f, 0.8f);
            outputSamples[frame * 2] = mixed;
            outputSamples[frame * 2 + 1] = mixed;
            outputPhase = !outputPhase;
            if (outputPhase) {
                for (Playback& voice : playback) {
                    if (voice.position < voice.count) ++voice.position;
                    if (voice.position >= voice.count) voice.count = 0;
                }
            }
        }
        return AAUDIO_CALLBACK_RESULT_CONTINUE;
    }

    void closeStreams() {
        active.store(false, std::memory_order_release);
        if (input) {
            AAudioStream_requestStop(input);
            AAudioStream_close(input);
            input = nullptr;
        }
        if (output) {
            AAudioStream_requestStop(output);
            AAudioStream_close(output);
            output = nullptr;
        }
    }

public:
    bool start(LanClient* client) {
        if (active.load(std::memory_order_acquire)) return true;
        network = client;
        for (Playback& voice : playback) voice = Playback{};
        packetCount = 0;
        hasPendingSample = false;
        outputPhase = false;

        AAudioStreamBuilder* builder = nullptr;
        if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK) {
            __android_log_print(ANDROID_LOG_ERROR, "manor", "Could not create voice input builder");
            return false;
        }
        AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_INPUT);
        AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_I16);
        AAudioStreamBuilder_setChannelCount(builder, 1);
        AAudioStreamBuilder_setSampleRate(builder, 48000);
        AAudioStreamBuilder_setInputPreset(builder, AAUDIO_INPUT_PRESET_VOICE_COMMUNICATION);
        AAudioStreamBuilder_setDataCallback(builder, captureCallback, this);
        aaudio_result_t result = AAudioStreamBuilder_openStream(builder, &input);
        AAudioStreamBuilder_delete(builder);
        if (result != AAUDIO_OK) {
            __android_log_print(ANDROID_LOG_ERROR, "manor", "Could not open voice input: %s",
                                AAudio_convertResultToText(result));
            input = nullptr;
            return false;
        }

        builder = nullptr;
        if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK) {
            __android_log_print(ANDROID_LOG_ERROR, "manor", "Could not create voice output builder");
            closeStreams();
            return false;
        }
        AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_OUTPUT);
        AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_FLOAT);
        AAudioStreamBuilder_setChannelCount(builder, 2);
        AAudioStreamBuilder_setSampleRate(builder, 48000);
        AAudioStreamBuilder_setUsage(builder, AAUDIO_USAGE_VOICE_COMMUNICATION);
        AAudioStreamBuilder_setDataCallback(builder, playbackCallback, this);
        result = AAudioStreamBuilder_openStream(builder, &output);
        AAudioStreamBuilder_delete(builder);
        if (result != AAUDIO_OK) {
            __android_log_print(ANDROID_LOG_ERROR, "manor", "Could not open voice output: %s",
                                AAudio_convertResultToText(result));
            output = nullptr;
            closeStreams();
            return false;
        }

        result = AAudioStream_requestStart(input);
        if (result == AAUDIO_OK) result = AAudioStream_requestStart(output);
        if (result != AAUDIO_OK) {
            __android_log_print(ANDROID_LOG_ERROR, "manor", "Could not start voice streams: %s",
                                AAudio_convertResultToText(result));
            closeStreams();
            return false;
        }
        active.store(true, std::memory_order_release);
        return true;
    }

    bool isActive() const {
        return active.load(std::memory_order_acquire);
    }

    void stop() {
        closeStreams();
    }

    ~VoiceChat() {
        stop();
    }
};
