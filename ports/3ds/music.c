#include <3ds.h>
#include <stdio.h>
#include <string.h>
#include "music.h"

typedef struct {
    ndspWaveBuf wave;
    float gain, from;
    bool playing;
} Track;

static Track tracks[2];
static bool enabled, music_ready, effects_ready;
static Music current;
static u64 started;

static bool load(int channel, const char *path)
{
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    long bytes = fseek(file, 0, SEEK_END) ? -1 : ftell(file);
    rewind(file);
    void *pcm = bytes > 0 && bytes <= 4000000 && !(bytes % 2) ? linearAlloc(bytes) : NULL;
    bool ok = pcm && fread(pcm, 1, bytes, file) == (size_t)bytes;
    fclose(file);
    if (!ok) {
        if (pcm) linearFree(pcm);
        return false;
    }
    DSP_FlushDataCache(pcm, bytes);
    ndspChnReset(channel);
    ndspChnSetRate(channel, 32000);
    ndspChnSetInterp(channel, NDSP_INTERP_LINEAR);
    ndspChnSetFormat(channel, NDSP_FORMAT_MONO_PCM16);
    tracks[channel].wave = (ndspWaveBuf){.data_vaddr=pcm, .nsamples=bytes/2, .looping=true};
    return true;
}

/* Channels 0 and 1 loop music. One short click and one longer cue
 * may play together. A new cue replaces the previous one in its group. */
enum { SHORT=2, LONG=3 };
static const struct { unsigned id, channel; } cues[SFX_COUNT]={
#define EFFECT(name, id, peak, group) [SFX_##name]={id, group},
#include "effects.def"
#undef EFFECT
};
static ndspWaveBuf samples[SFX_COUNT];

static bool load_effects(void)
{
    FILE *f=fopen("romfs:/effects.bin","rb");
    if (!f) return false;
    char magic[4];
    bool ok=fread(magic,1,4,f)==4 && !memcmp(magic,"SFX1",4);
    for (int i=1; ok && i<SFX_COUNT; i++) {
        u32 header[2];
        if (fread(header,sizeof header,1,f)!=1 || header[0]!=cues[i].id ||
            !header[1] || header[1]>96000) {
            ok=false;
            break;
        }
        size_t bytes=header[1]*sizeof(s16);
        void *pcm=linearAlloc(bytes);
        samples[i]=(ndspWaveBuf){.data_vaddr=pcm,.nsamples=header[1]};
        ok=pcm && fread(pcm,1,bytes,f)==bytes;
        if (ok) DSP_FlushDataCache(pcm,bytes);
    }
    fclose(f);
    if (!ok) return false;
    for (int ch=SHORT; ch<=LONG; ch++) {
        ndspChnReset(ch);
        ndspChnSetRate(ch,32000);
        ndspChnSetFormat(ch,NDSP_FORMAT_MONO_PCM16);
        ndspChnSetInterp(ch,NDSP_INTERP_LINEAR);
        float mix[12]={1,1};
        ndspChnSetMix(ch,mix);
    }
    return true;
}

void play_effect(Effect effect)
{
    if (!effects_ready || effect<=SFX_NONE || effect>=SFX_COUNT) return;
    unsigned ch=cues[effect].channel;
    ndspChnWaveBufClear(ch);
    samples[effect].status=NDSP_WBUF_FREE;
    ndspChnWaveBufAdd(ch,&samples[effect]);
}

void music_exit(void)
{
    if (!enabled) return;
    for (int i=0; i<=LONG; i++) ndspChnWaveBufClear(i);
    ndspExit();
    for (int i=0; i<2; i++)
        if (tracks[i].wave.data_vaddr) linearFree((void *)tracks[i].wave.data_vaddr);
    for (int i=1; i<SFX_COUNT; i++)
        if (samples[i].data_vaddr) linearFree((void *)samples[i].data_vaddr);
    enabled=music_ready=effects_ready=false;
}

void music_init(void)
{
    if (R_FAILED(ndspInit())) return;
    enabled=true;
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    music_ready=load(0,"romfs:/loading.pcm") && load(1,"romfs:/ordering.pcm");
    effects_ready=load_effects();
    if (!music_ready && !effects_ready) {
        music_exit();
        return;
    }
    current=QUIET;
    music_tick(LOADING);
}

void music_tick(Music scene)
{
    if (!music_ready) return;
    u64 now=osGetTime();
    /* Cached links can jump straight from cart to QR. Always give the
     * loading cue time to arrive before starting its final fade. */
    if (scene==QUIET && (current==ORDERING ||
        (current==CHECKING_OUT && now-started<1000))) scene=CHECKING_OUT;
    if (scene!=current) {
        started=now;
        current=scene;
        for (int i=0; i<2; i++) tracks[i].from=tracks[i].gain;
    }
    u64 ms=now-started;
    unsigned duration=scene==QUIET ? 2400 : 650;
    float t=ms>=duration ? 1.f : (float)ms/duration;
    t=t*t*(3-2*t);
    for (int i=0; i<2; i++) {
        Track *track=&tracks[i];
        bool wanted=scene!=QUIET && i==(scene==ORDERING);
        float gain=(1-t)*track->from + t*(wanted ? .62f : 0);
        if (gain==track->gain) continue;
        track->gain=gain;
        float mix[12]={gain,gain};
        ndspChnSetMix(i,mix);
        if (gain>0 && !track->playing) {
            track->wave.status=NDSP_WBUF_FREE;
            ndspChnWaveBufAdd(i,&track->wave);
            track->playing=true;
        } else if (!gain && track->playing) {
            ndspChnWaveBufClear(i);
            track->playing=false;
        }
    }
}
