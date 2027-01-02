#include "tr_local.h"
#include "vk_runtime_profile.h"

RuntimeProfileCounters vkRuntimeProfile;
static cvar_t *runtimeProfileMode;
namespace {
struct FrameIntervals {
    uint64_t previous, samples, sum, peak, stalls, buckets[2001];
    // Measure deltas between frame beginnings. Nested stages overlap.
    // No disk or console I/O during capture, even when frames are slow.
    using Totals=std::array<uint64_t,static_cast<size_t>(RuntimeStage::Count)>;
    struct SlowInterval { uint64_t frame, duration; Totals stages; };
    SlowInterval slow[8];
    Totals prior;
    void tick() {
        const auto now=ImageTimeUs();
        Totals current;
        for(size_t i=0;i<current.size();++i)
            current[i]=vkRuntimeProfile.get(static_cast<RuntimeStage>(i)).microseconds;
        if(previous && now>=previous) {
            uint64_t us=now-previous;
            if(us>=12000 && us>slow[7].duration) {
                unsigned k=7;
                while(k && slow[k-1].duration<us) {
                    slow[k]=slow[k-1];
                    --k;
                }
                auto &record=slow[k];
                record.frame=vkRuntimeProfile.frameCount()-1;
                record.duration=us;
                for(size_t j=0;j<current.size();++j)
                    record.stages[j]=current[j]-prior[j];
            }
            ++samples;sum+=us;
            if(us>peak)peak=us;
            if(us>50000)++stalls;
            ++buckets[us>=200000?2000:us/100];
        }
        prior=current;
        previous=now;
    }
    double percentile(unsigned p) const {
        uint64_t accumulated=0;
        for(unsigned i=0;i<2001;i++) {
            accumulated+=buckets[i];
            if(accumulated*100>=samples*p)return i*.1;
        }
        return 200;
    }
} intervals={};
}
void R_RecordFrameInterval() {
    if(vkRuntimeProfile.getLevel() && vkRuntimeProfile.ownsThread())intervals.tick();
}

void R_UpdateRuntimeProfile() {
    if(!runtimeProfileMode || !runtimeProfileMode->integer)
        intervals.previous=0;
    vkRuntimeProfile.setLevel(runtimeProfileMode ? static_cast<unsigned>(runtimeProfileMode->integer) : 0);
}
void R_InitRuntimeProfile() {
    runtimeProfileMode = ri.Cvar_Get("r_runtimeProfile", "0", CVAR_NONE,
        "Collect owning-thread Vulkan runtime stages: 0 off, 1 coarse, 2 finer with GPU ambient timestamps; use r_runtimeProfileReset/Report");
    ri.Cvar_CheckRange(runtimeProfileMode, 0, 2, qtrue);
    vk_clear_ambient_times(); intervals={}; vkRuntimeProfile.reset(); R_UpdateRuntimeProfile();
}
void R_ResetRuntimeProfile() { if(!vkRuntimeProfile.ownsThread())return; vk_clear_ambient_times(); intervals={}; vkRuntimeProfile.reset(); R_UpdateRuntimeProfile(); }
void R_ReportRuntimeProfile() {
    if (!vkRuntimeProfile.ownsThread()) return;
    vk_report_ambient_times();
    if(intervals.samples)ri.Printf(PRINT_ALL,
        "FRAMEINTERVAL n=%llu avg=%.3f p95=%.1f p99=%.1f max=%.3f over50=%llu ms\n",
        (unsigned long long)intervals.samples,intervals.sum/(1000.*intervals.samples),
        intervals.percentile(95),intervals.percentile(99),intervals.peak/1000.,(unsigned long long)intervals.stalls);
    for(const auto &h:intervals.slow) {
        if(!h.duration)break;
        const auto ms=[&](RuntimeStage stage){return h.stages[static_cast<size_t>(stage)]/1000.;};
        ri.Printf(PRINT_ALL,"SLOWINTERVAL frame=%llu ms=%.3f gpuWait=%.3f acquire=%.3f present=%.3f scene=%.3f backend=%.3f sunlight=%.3f cascadeWait=%.3f gi=%.3f lamps=%.3f draw=%.3f\n",
            (unsigned long long)h.frame,h.duration/1000.,ms(RuntimeStage::GpuWait),ms(RuntimeStage::Acquire),
            ms(RuntimeStage::Present),ms(RuntimeStage::Scene),ms(RuntimeStage::Backend),ms(RuntimeStage::SunCasters),
            ms(RuntimeStage::CascadeWait),ms(RuntimeStage::Irradiance),ms(RuntimeStage::LampShadows),ms(RuntimeStage::SurfaceDraw));
    }
    const uint64_t frames = vkRuntimeProfile.frameCount();
    if (!frames && !vkRuntimeProfile.get(RuntimeStage::Scene).calls && !vkRuntimeProfile.get(RuntimeStage::Backend).calls) return;
    static const char *names[] = {"scene build", "world traversal", "Ghoul2 frontend", "Ghoul2 skeleton",
        "backend commands", "GPU idle/fence wait", "swapchain acquire", "queue present", "Ghoul2 bolt", "Ghoul2 bone transform", "shader iterator", "leaf visibility",
        "lamp shadow maps", "world lighting", "water mask", "moving geometry", "moving geometry tree",
        "sun caster collection", "lamp mist", "GI probes", "cascade wait", "lighting upload", "surface draw", "ambient pass recording"};
    static_assert(ARRAY_LEN(names) == static_cast<size_t>(RuntimeStage::Count), "Runtime stage names must match counters");
    ri.Printf(PRINT_ALL, "RUNTIMEPROFILE Vulkan: %llu frames, %.3f ms interval; owning-thread elapsed, nested totals overlap; instrumentation changes timing\n",
        static_cast<unsigned long long>(frames), vkRuntimeProfile.elapsed() / 1000.0);
    for (size_t i = 0; i < ARRAY_LEN(names); ++i) {
        const auto &counter = vkRuntimeProfile.get(static_cast<RuntimeStage>(i));
        if (!counter.calls) continue;
        ri.Printf(PRINT_ALL, "RUNTIMEPROFILE %s: %llu calls, %.3f ms total, %.6f ms/call, %.6f ms/frame\n", names[i],
            static_cast<unsigned long long>(counter.calls), counter.microseconds / 1000.0,
            counter.microseconds / (1000.0 * counter.calls), frames ? counter.microseconds / (1000.0 * frames) : 0.0);
    }
}
void R_ShutdownRuntimeProfile() { R_ReportRuntimeProfile(); vkRuntimeProfile.setLevel(0); }
