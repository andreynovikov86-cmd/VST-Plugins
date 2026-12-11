#include <AudioToolbox/AudioToolbox.h>
#include <dlfcn.h>
#include <cmath>
#include <cstdio>
#include <vector>

struct Source { unsigned long long position = 0; };

static OSStatus input(void* pointer, AudioUnitRenderActionFlags*, const AudioTimeStamp*,
                      UInt32, UInt32 frames, AudioBufferList* data)
{
    auto& source = *static_cast<Source*>(pointer);
    for (UInt32 channel = 0; channel < data->mNumberBuffers; ++channel)
    {
        auto* destination = static_cast<float*>(data->mBuffers[channel].mData);
        if (destination == nullptr) return kAudio_ParamError;
        for (UInt32 frame = 0; frame < frames; ++frame)
            destination[frame] = 0.2f * std::sin(2.0 * 3.141592653589793 * 1000.0
                                               * double(source.position + frame) / 48000.0);
        data->mBuffers[channel].mDataByteSize = frames * sizeof(float);
    }
    source.position += frames;
    return noErr;
}

static bool check(const char* action, OSStatus status)
{
    std::printf("%s: %d\n", action, int(status));
    return status == noErr;
}

int main(int argc, char** argv)
{
    if (argc != 2) return 1;
    auto* library = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (library == nullptr) { std::printf("dlopen failed: %s\n", dlerror()); return 2; }
    auto factory = reinterpret_cast<AudioComponentFactoryFunction>(dlsym(library, "MixCompAUFactory"));
    if (factory == nullptr) { std::puts("factory symbol missing"); return 3; }
    const AudioComponentDescription description { kAudioUnitType_Effect, 'MxCo', 'AnNv', kAudioComponentFlag_SandboxSafe, 0 };
    auto component = AudioComponentRegister(&description, CFSTR("Andrey Novikov: MixComp"), 256, factory);
    if (component == nullptr) { std::puts("direct factory registration failed"); return 4; }
    AudioUnit unit = nullptr;
    if (!check("AudioComponentInstanceNew", AudioComponentInstanceNew(component, &unit))) return 5;
    const AudioStreamBasicDescription format { 48000.0, kAudioFormatLinearPCM,
        kAudioFormatFlagsNativeFloatPacked | kAudioFormatFlagIsNonInterleaved,
        4, 1, 4, 2, 32, 0 };
    if (!check("Input format", AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat,
        kAudioUnitScope_Input, 0, &format, sizeof(format)))) return 6;
    if (!check("Output format", AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat,
        kAudioUnitScope_Output, 0, &format, sizeof(format)))) return 7;
    Source source;
    const AURenderCallbackStruct callback { input, &source };
    if (!check("Input callback", AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback,
        kAudioUnitScope_Input, 0, &callback, sizeof(callback)))) return 8;
    if (!check("AudioUnitInitialize", AudioUnitInitialize(unit))) return 9;
    Float64 latency = 0.0;
    UInt32 latencyBytes = sizeof(latency);
    check("Latency", AudioUnitGetProperty(unit, kAudioUnitProperty_Latency,
          kAudioUnitScope_Global, 0, &latency, &latencyBytes));
    std::printf("Latency in samples at48k: %.3f\n", latency * 48000.0);
    std::vector<float> left(256), right(256);
    struct StereoBufferList { UInt32 count; AudioBuffer buffers[2]; } buffers { 2,
        {{1, UInt32(256 * sizeof(float)), left.data()}, {1, UInt32(256 * sizeof(float)), right.data()}} };
    auto* list = reinterpret_cast<AudioBufferList*>(&buffers);
    AudioTimeStamp timestamp {};
    timestamp.mFlags = kAudioTimeStampSampleTimeValid;
    double energy = 0.0, stereoDifference = 0.0;
    for (int block = 0; block < 1024; ++block)
    {
        AudioUnitRenderActionFlags flags = 0;
        timestamp.mSampleTime = block * 256.0;
        const auto status = AudioUnitRender(unit, &flags, &timestamp, 0, 256, list);
        if (status != noErr) { check("AudioUnitRender", status); return 10; }
        for (size_t frame = 0; frame < left.size(); ++frame)
        {
            if (!std::isfinite(left[frame]) || !std::isfinite(right[frame])) return 11;
            if (block >= 512)
            {
                energy += double(left[frame]) * left[frame];
                stereoDifference = std::fmax(stereoDifference, std::abs(double(left[frame]) - right[frame]));
            }
        }
    }
    const auto rms = std::sqrt(energy / (512 * 256));
    std::printf("Rendered1024blocks; settled RMS %.6f, stereo max difference %.9f\n", rms, stereoDifference);
    check("AudioUnitUninitialize", AudioUnitUninitialize(unit));
    check("AudioComponentInstanceDispose", AudioComponentInstanceDispose(unit));
    return rms > 0.01 && rms < 1.0 && stereoDifference < 1.0e-6 ? 0 : 12;
}
