// Standalone impulse comparison for the Steam Audio 4.8.1 C API.
// No audio device, game, or map is used. See PORTING.md for the build command.
#include <phonon.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

static void check(IPLerror status) {
    if (status != IPL_STATUS_SUCCESS) {
        std::fprintf(stderr, "Steam Audio status %d\n", status);
        std::exit(1);
    }
}

static int peak(const std::vector<float>& samples) {
    return std::max_element(samples.begin(), samples.end(), [](float a, float b) {
        return std::abs(a) < std::abs(b);
    }) - samples.begin();
}

static void measure(IPLContext context, IPLAudioSettings spec, IPLHRTF hrtf,
                    IPLHRTFInterpolation mode, int angle) {
    IPLBinauralEffectSettings settings{};
    settings.hrtf = hrtf;
    IPLBinauralEffect effect{};
    check(iplBinauralEffectCreate(context, &spec, &settings, &effect));

    IPLBinauralEffectParams params{};
    params.spatialBlend = 1.0f;
    params.hrtf = hrtf;
    params.interpolation = mode;
    const double radians = angle * std::acos(-1.0) / 180;
    params.direction = {float(std::sin(radians)), 0, -float(std::cos(radians))};

    const int n = spec.frameSize;
    std::vector<float> mono(n), left(n), right(n);
    mono[n / 4] = 0.5f;
    float* in[] = {mono.data()};
    float* out[] = {left.data(), right.data()};
    IPLAudioBuffer input{1, n, in}, output{2, n, out};
    iplBinauralEffectApply(effect, &params, &input, &output);
    const int a = peak(left), b = peak(right);
    std::printf("%d/%d %-8s %3d   peaks: %d %d    L-R: %3d samples    abs: %.4f %.4f\n",
                spec.samplingRate, n, mode == IPL_HRTFINTERPOLATION_NEAREST ? "nearest" : "bilinear",
                angle, a, b, a - b, std::abs(left[a]), std::abs(right[b]));
    iplBinauralEffectRelease(&effect);
}

int main() {
    IPLContext context{};
    IPLContextSettings settings{};
    settings.version = STEAMAUDIO_VERSION;
    check(iplContextCreate(&settings, &context));
    for (auto spec : {IPLAudioSettings{44100, 2048}, IPLAudioSettings{44100, 512},
                      IPLAudioSettings{48000, 1024}}) {
        IPLHRTFSettings hrtfSettings{};
        hrtfSettings.type = IPL_HRTFTYPE_DEFAULT;
        hrtfSettings.volume = 1.0f;
        IPLHRTF hrtf{};
        check(iplHRTFCreate(context, &spec, &hrtfSettings, &hrtf));
        for (auto mode : {IPL_HRTFINTERPOLATION_NEAREST, IPL_HRTFINTERPOLATION_BILINEAR}) {
            for (int angle : {-90, -45, 0, 45, 90})
                measure(context, spec, hrtf, mode, angle);
        }
        iplHRTFRelease(&hrtf);
    }
    iplContextRelease(&context);
}
