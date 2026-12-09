#pragma once

#include <AL/al.h>
#include <AL/alc.h>
#include <thread>
#include <atomic>
#include <vector>
#include <cmath>
#include <random>
#include <chrono>
#include <algorithm>

class Sound_engine {
public:
    static constexpr int SAMPLE_RATE = 44100;
    static constexpr int BUFFER_SIZE = 1024;
    static constexpr int NUM_BUFFERS = 3;

    Sound_engine() { bankL.init(1.0f); bankR.init(1.035f); initOpenAL(); }
    ~Sound_engine() { stop(); cleanupOpenAL(); }

    void start() {
        if (isRunning.load() || !context) return;
        alcMakeContextCurrent(context);

        std::vector<short> tmp(BUFFER_SIZE);
        for (int i = 0; i < NUM_BUFFERS; ++i) {
            generateSamples(tmp.data(), BUFFER_SIZE);
            alBufferData(buffers[i], AL_FORMAT_MONO16, tmp.data(),
                         BUFFER_SIZE * sizeof(short), SAMPLE_RATE);
            alSourceQueueBuffers(source, 1, &buffers[i]);
        }
        alSourcePlay(source);

        isRunning.store(true);
        alcMakeContextCurrent(nullptr);
        audioThread = std::thread(&Sound_engine::audioLoop, this);
    }

    void stop() {
        if (!isRunning.load()) return;
        isRunning.store(false);
        if (audioThread.joinable()) audioThread.join();
        alcMakeContextCurrent(context);
        alSourceStop(source);
        ALint queued = 0;
        alGetSourcei(source, AL_BUFFERS_QUEUED, &queued);
        while (queued-- > 0) {
            ALuint b;
            alSourceUnqueueBuffers(source, 1, &b);
        }
    }

    void setRPM(float v)      { rpm.store(std::clamp(v, 600.0f, 7000.0f)); }
    void setThrottle(float v) { throttle.store(std::clamp(v, 0.0f, 1.0f)); }
    void setGain(float v)     { gain.store(std::clamp(v, 0.0f, 4.0f)); spatialDirty.store(true); }

    void setSpatial(bool world) { relative.store(!world); spatialDirty.store(true); }
    void setPosition(float x, float y, float z) {
        posX.store(x); posY.store(y); posZ.store(z); spatialDirty.store(true);
    }
    void setVelocity(float x, float y, float z) {
        velX.store(x); velY.store(y); velZ.store(z); spatialDirty.store(true);
    }
    void setListener(float px, float py, float pz, float vx, float vy, float vz) {
        lisPX.store(px); lisPY.store(py); lisPZ.store(pz);
        lisVX.store(vx); lisVY.store(vy); lisVZ.store(vz);
        listenerDirty.store(true);
    }

private:
    ALCdevice*  device  = nullptr;
    ALCcontext* context = nullptr;
    ALuint source = 0;
    ALuint buffers[NUM_BUFFERS] = {0};
    std::thread audioThread;
    std::atomic<bool> isRunning{false};

    std::atomic<float> rpm{600.0f}, throttle{0.0f}, gain{1.0f};
    std::atomic<bool>  relative{true}, spatialDirty{true}, listenerDirty{true};
    std::atomic<float> posX{0}, posY{0}, posZ{0}, velX{0}, velY{0}, velZ{0};
    std::atomic<float> lisPX{0}, lisPY{0}, lisPZ{0}, lisVX{0}, lisVY{0}, lisVZ{0};

    void initOpenAL() {
        device = alcOpenDevice(nullptr);
        if (!device) return;
        context = alcCreateContext(device, nullptr);
        if (!context) { alcCloseDevice(device); device = nullptr; return; }
        alcMakeContextCurrent(context);
        alGenSources(1, &source);
        alGenBuffers(NUM_BUFFERS, buffers);
        alSourcef(source, AL_GAIN, 1.0f);
        alSourcei(source, AL_LOOPING, AL_FALSE);
        alSourcei(source, AL_SOURCE_RELATIVE, AL_TRUE);
        alSourcef(source, AL_REFERENCE_DISTANCE, 6.0f);
        alSourcef(source, AL_MAX_DISTANCE, 250.0f);
        alDistanceModel(AL_INVERSE_DISTANCE_CLAMPED);
        alDopplerFactor(1.0f);
    }

    void cleanupOpenAL() {
        stop();
        if (!context) { if (device) alcCloseDevice(device); return; }
        alcMakeContextCurrent(context);
        if (source) alDeleteSources(1, &source);
        if (buffers[0]) alDeleteBuffers(NUM_BUFFERS, buffers);
        alcMakeContextCurrent(nullptr);
        alcDestroyContext(context);
        if (device) alcCloseDevice(device);
        context = nullptr; device = nullptr;
    }

    void applySpatial() {
        if (spatialDirty.exchange(false)) {
            alSourcei(source, AL_SOURCE_RELATIVE, relative.load() ? AL_TRUE : AL_FALSE);
            alSource3f(source, AL_POSITION, posX.load(), posY.load(), posZ.load());
            alSource3f(source, AL_VELOCITY, velX.load(), velY.load(), velZ.load());
            alSourcef(source, AL_GAIN, gain.load());
        }
        if (listenerDirty.exchange(false)) {
            alListener3f(AL_POSITION, lisPX.load(), lisPY.load(), lisPZ.load());
            alListener3f(AL_VELOCITY, lisVX.load(), lisVY.load(), lisVZ.load());
        }
    }

    void audioLoop() {
        alcMakeContextCurrent(context);
        std::vector<short> tmp(BUFFER_SIZE);
        while (isRunning.load()) {
            applySpatial();
            ALint processed = 0;
            alGetSourcei(source, AL_BUFFERS_PROCESSED, &processed);
            while (processed-- > 0) {
                ALuint b;
                alSourceUnqueueBuffers(source, 1, &b);
                generateSamples(tmp.data(), BUFFER_SIZE);
                alBufferData(b, AL_FORMAT_MONO16, tmp.data(),
                             BUFFER_SIZE * sizeof(short), SAMPLE_RATE);
                alSourceQueueBuffers(source, 1, &b);
            }
            ALint state = 0;
            alGetSourcei(source, AL_SOURCE_STATE, &state);
            if (state != AL_PLAYING) alSourcePlay(source);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        alcMakeContextCurrent(nullptr);
    }

    constexpr static float PI     = 3.14159265359f;
    constexpr static float TWO_PI = 6.28318530718f;

    struct Resonator {
        float f = 0, damp = 0, gain = 0, invF = 1;
        float low = 0, band = 0;
        void init(float fc, float d, float g) {
            f = 2.0f * std::sin(PI * fc / SAMPLE_RATE);
            damp = d; gain = g; invF = 1.0f / f;
        }
        float process(float x) {
            x *= invF;
            low += f * band;
            float high = x - low - damp * band;
            band += f * high;
            return band * gain;
        }
    };

    struct Bank {
        Resonator res[6];
        float pulseEnv = 0, noiseEnv = 0, popEnv = 0;
        float nLow = 0, nBand = 0;
        void init(float detune) {
            const float fc[6] = { 70, 130, 240, 420, 750, 1400 };
            const float d[6]  = { 0.09f, 0.07f, 0.06f, 0.07f, 0.09f, 0.13f };
            const float g[6]  = { 0.55f, 0.8f, 1.1f, 0.9f, 0.6f, 0.4f };
            for (int i = 0; i < 6; ++i) res[i].init(fc[i] * detune, d[i], g[i]);
        }
    };
    Bank bankL, bankR;

    struct FireEvent { float pos; int bank; float gain; };
    static constexpr FireEvent events[8] = {
        {   0.0f/720, 0, 1.00f }, {  90.0f/720, 1, 0.95f },
        { 180.0f/720, 1, 1.04f }, { 270.0f/720, 0, 0.97f },
        { 360.0f/720, 1, 1.02f }, { 450.0f/720, 0, 0.93f },
        { 540.0f/720, 0, 1.06f }, { 630.0f/720, 1, 0.96f },
    };
    static constexpr float POP_W[6] = { 0.2f, 0.3f, 0.5f, 1.0f, 1.3f, 1.6f };

    float cyclePhase = 0;
    float smoothRpm = 600, smoothLoad = 0, prevRpm = 600;
    float idlePhase = 0, idleWalk = 0;
    float dcX = 0, dcY = 0, intakeLP = 0;
    unsigned sampleCount = 0;

    std::mt19937 rng{std::random_device{}()};
    std::uniform_real_distribution<float> rand01{0.0f, 1.0f};

    void generateSamples(short* out, int n) {
        const float targetRpm  = rpm.load();
        const float targetLoad = throttle.load();

        const float rpmUp = 1.0f - std::exp(-1.0f / (0.06f * SAMPLE_RATE));
        const float rpmDn = 1.0f - std::exp(-1.0f / (0.12f * SAMPLE_RATE));
        const float ldUp  = 1.0f - std::exp(-1.0f / (0.05f * SAMPLE_RATE));
        const float ldDn  = 1.0f - std::exp(-1.0f / (0.15f * SAMPLE_RATE));

        for (int i = 0; i < n; ++i) {
            float effRpm = targetRpm;
            if (targetRpm <= 900.0f) {
                idlePhase += 0.6f / SAMPLE_RATE;
                if (idlePhase >= 1.0f) idlePhase -= 1.0f;
                if ((sampleCount & 255) == 0) idleWalk = rand01(rng) * 2.0f - 1.0f;
                effRpm += std::sin(TWO_PI * idlePhase) * 14.0f + idleWalk * 10.0f;
            }
            smoothRpm  += (effRpm - smoothRpm) * (effRpm > smoothRpm ? rpmUp : rpmDn);
            smoothLoad += (targetLoad - smoothLoad) * (targetLoad > smoothLoad ? ldUp : ldDn);
            ++sampleCount;

            const float L  = smoothLoad;
            const float rn = smoothRpm / 7000.0f;
            const float comp = 1.0f + 3.0f * (1.0f - rn) * (1.0f - rn) * (1.0f - rn);

            const float inc = smoothRpm / 120.0f / SAMPLE_RATE;
            const float width = (SAMPLE_RATE * 120.0f / smoothRpm) * (55.0f / 720.0f);
            const float pNorm = 1.0f / width;
            const float pDec  = 1.0f - pNorm;
            const float nDec  = 1.0f - 2.0f * pNorm;

            float prev = cyclePhase;
            cyclePhase += inc;
            if (cyclePhase >= 1.0f) cyclePhase -= 1.0f;

            float dropRate = (prevRpm - smoothRpm) * SAMPLE_RATE;
            float overrun  = std::clamp(dropRate / 1500.0f, 0.0f, 1.0f);
            float popProb  = (L < 0.15f && smoothRpm > 2600.0f) ? 0.04f + 0.18f * overrun : 0.0f;

            for (const auto& e : events) {
                bool hit = (prev < cyclePhase)
                    ? (e.pos > prev && e.pos <= cyclePhase)
                    : (e.pos > prev || e.pos <= cyclePhase);
                if (!hit) continue;
                float amp = e.gain * (0.5f + 0.5f * L) * (0.92f + 0.16f * rand01(rng)) * comp;
                if (smoothRpm < 950.0f && L < 0.15f && rand01(rng) < 0.05f) amp *= 0.35f;
                Bank& b = e.bank ? bankR : bankL;
                b.pulseEnv = amp;
                b.noiseEnv = amp * (0.35f + 0.65f * L);
                if (popProb > 0.0f && rand01(rng) < popProb)
                    b.popEnv = (0.6f + 0.8f * rand01(rng)) * comp;
            }
            prevRpm = smoothRpm;

            const float w[6] = {
                (1.0f - rn) * std::sqrt(1.0f - rn), 1.0f - 0.4f * rn, 1.0f,
                0.35f + 0.75f * L, 0.25f + 0.85f * L, 0.15f + 0.9f * L
            };
            const float fch = TWO_PI * (800.0f + 2500.0f * rn) / SAMPLE_RATE;

            float mix = 0.0f;
            Bank* banks[2] = { &bankL, &bankR };
            for (Bank* bp : banks) {
                Bank& b = *bp;
                float exc = b.pulseEnv * pNorm;  b.pulseEnv *= pDec;
                float pop = b.popEnv * 0.035f;   b.popEnv *= 0.965f;
                float s = 0.0f;
                for (int k = 0; k < 6; ++k)
                    s += b.res[k].process(exc * w[k] + pop * POP_W[k]);

                float noise = rand01(rng) * 2.0f - 1.0f;
                b.nLow += fch * b.nBand;
                float nh = noise - b.nLow - 0.5f * b.nBand;
                b.nBand += fch * nh;
                s += b.nBand * std::max(b.noiseEnv, b.popEnv * 1.5f) * 0.8f;
                b.noiseEnv *= nDec;
                mix += s * 0.5f;
            }

            intakeLP += 0.15f * ((rand01(rng) * 2.0f - 1.0f) - intakeLP);
            mix += intakeLP * (0.02f + 0.14f * L * L) * (0.3f + 0.7f * rn) * comp;

            float y = mix - dcX + 0.995f * dcY;
            dcX = mix; dcY = y;
            float v = std::tanh(y * 1.3f * (1.0f + 1.2f * L)) * 0.65f * (0.6f + 0.4f * L);
            out[i] = static_cast<short>(std::clamp(v * 32767.0f, -32768.0f, 32767.0f));
        }
    }
};