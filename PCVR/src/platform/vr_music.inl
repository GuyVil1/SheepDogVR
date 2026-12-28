// Optional PCVR music. Only the historical music buffer runs this bus.
// Keep its cursor and notifications alive, so a missing file needs no reload.
#include "options.h"
#include "vr_music.h"
namespace {
constexpr int Jungle=4, Intro=13, Original=-1, Fade=AUDIO_RATE*8/10;
struct Master { const char *name; int frames; float gain; int lead, tail; };
// Indexed by the MusicVoice.BSV bank (104..116), not by scene number.
// The measured trim/gain applies only to the delivered master lengths.
const Master masters[]={
    {"DNBASS_v2_Remastered.wav",8112196,.51182f,15193,38687},
    {"FRONZYLAST_v3_remastered.wav",7923447,.48510f,17389,28444},
    {"JAMI Full_Remastered.wav",8486163,.55345f,10336,9609},
    {"JAZZ90_v3_Remastered.wav",8533791,.54295f,9675,1264},
    {"Jungle_v1_Remastered.wav",2440967,.81967f,0,0},
    {"JUNGLERHODES01_v2_Remastered.wav",8413839,.55009f,13399,24329},
    {"JUNGLETUTORIAL_v2_Remastered.wav",9325828,.53063f,9043,20237},
    {"Luney_v2_Remastered.wav",9720963,.54956f,11175,10157},
    {"Mix Jami_v2_Remastered.wav",10191951,.59177f,10922,9867},
    {"NEWS1LAST_v2_Remastered.wav",10287207,.57251f,9451,29723},
    {"ROAD MARECAGE_v2_Remastered.wav",8787807,.52266f,15261,21190},
    {"Trip_v1_Remastered.wav",10243107,.57493f,8475,34391},
    {"Zilla_v2_Remastered.wav",8156295,.55429f,8879,5449},
    {"Introduction_generique_trailer.wav",2898875,.82f,0,0}
};
struct Track {
    Uint8 *pcm;
    int first, end, rate;
    double pos;
    float gain;
};
struct Asset { char path[2048]; Sint64 offset; int frames, rate; };
Asset assets[14];
bool complete, scanned, started, finished, hasIntro;
Uint64 probeAt, startTime;
thread_local bool musicBuffer;

// Main thread only. Bound every chunk before reading or allocating PCM.
bool probe(Asset &a, const char *root, int id, bool opening)
{
    a={};
    if (SDL_snprintf(a.path,sizeof a.path,"%s/%s/%s",root,opening?"Opening":"Remastered",masters[id].name)
        >= (int)sizeof a.path) return false;
    SDL_IOStream *io=SDL_IOFromFile(a.path,"rb");
    if (!io) return false;
    const Sint64 length=SDL_GetIOSize(io);
    auto read=[&](){
        Uint32 riff,size,wave;
        if (length<44 || length>256*1024*1024 ||
            !SDL_ReadU32LE(io,&riff) || riff!=0x46464952 || !SDL_ReadU32LE(io,&size) ||
            size+8LL!=length || !SDL_ReadU32LE(io,&wave) || wave!=0x45564157) return false;
        for (int i=0;i<128;++i) {
            Uint32 tag,n;
            if (!SDL_ReadU32LE(io,&tag) || !SDL_ReadU32LE(io,&n)) return false;
            const Sint64 at=SDL_TellIO(io);
            if (at<0 || at+n>length) return false;
            if (tag==0x20746d66) {
                Uint16 format,ch,block,bits;
                Uint32 rate,bytes;
                if (n<16 || !SDL_ReadU16LE(io,&format) || format!=1 || !SDL_ReadU16LE(io,&ch) || ch!=2 ||
                    !SDL_ReadU32LE(io,&rate) || (rate!=44100 && rate!=48000) ||
                    !SDL_ReadU32LE(io,&bytes) || bytes!=4*rate || !SDL_ReadU16LE(io,&block) || block!=4 ||
                    !SDL_ReadU16LE(io,&bits) || bits!=16) return false;
                a.rate=(int)rate;
            } else if (tag==0x61746164) {
                if (!a.rate || n%4 || n/4 < (unsigned)a.rate*(id==Intro?12:1)) return false;
                a.frames=n/4;
                a.offset=at;
                return true;
            }
            if (SDL_SeekIO(io,at+n+(n&1),SDL_IO_SEEK_SET)<0) return false;
        }
        return false;
    };
    bool valid=read();
    SDL_CloseIO(io);
    if (!valid) a={};
    return valid;
}
void scan()
{
    const Uint64 now=SDL_GetTicks();
    if (scanned && now<probeAt) return;
    probeAt=now+2000;
    char folder[1900];
    const char *root=SDL_getenv("SDW_VR_AUDIO_DIR");
    if (!root) {
        const char *local=SDL_getenv("LOCALAPPDATA");
        if (!local) return;
        SDL_snprintf(folder,sizeof folder,"%s/SheepDogVR-Audio/Audio",local);
        root=folder;
    }
    bool full=true;
    for (int i=0;i<=Intro;i++) {
        bool ok=probe(assets[i],root,i,i==Intro||i==Jungle);
        if (!ok && i==Jungle) ok=probe(assets[i],root,i,false);
        // Keep private overrides and a separately installed pack. Only the title
        // pair ships with the game. Never use shipped files for other slots.
        if (!ok && (i==Intro || i==Jungle)) {
#ifdef __ANDROID__
            ok=probe(assets[i],"assets://Audio",i,true);
#else
            const char *base=SDL_GetBasePath();
            char bundled[1900];
            if (base && SDL_snprintf(bundled,sizeof bundled,"%sAudio",base)<(int)sizeof bundled)
                ok=probe(assets[i],bundled,i,true);
#endif
        }
        if (!ok && i<Intro) full=false;
    }
    if (!scanned || complete!=full)
        SDL_Log("POLISH-004 intro=%d jungle=%d complete=%d",!!assets[Intro].frames,!!assets[Jungle].frames,full);
    complete=full;
    scanned=true;
}
Track load(int id)
{
    const Asset &a=assets[id];
    if (!a.frames) return {};
    SDL_IOStream *io=SDL_IOFromFile(a.path,"rb");
    if (!io) return {};
    const size_t bytes=a.frames*4u;
    Uint8 *ptr=(Uint8*)SDL_malloc(bytes);
    bool ok=ptr && SDL_SeekIO(io,a.offset,SDL_IO_SEEK_SET)==a.offset && SDL_ReadIO(io,ptr,bytes)==bytes;
    SDL_CloseIO(io);
    if (!ok) { SDL_free(ptr); return {}; }
    const Master &m=masters[id];
    bool known=a.frames==m.frames;
    int first=known?m.lead:0;
    return {ptr,first,a.frames-(known?m.tail:0),a.rate,(double)first,known?m.gain:.75f};
}

// Called under SDL's audio-stream lock. No disk access or allocation.
struct Bus {
    Track tracks[14];
    int from=Original,to=Original,remaining=0;
    Uint64 introFrames=0, blockStart=0, blockTime=0;
    void select(int id,bool instant=false) {
        if (to==id) return;
        if (remaining && from==id && !instant) {
            from=to; to=id; remaining=Fade-remaining;
            return;
        }
        from=to; to=id; remaining=instant?0:Fade;
        if (id!=Original) tracks[id].pos=tracks[id].first;
    }
    void sample(int id,float &l,float &r) {
        if (id==Original) return;
        Track &t=tracks[id];
        const Sint16 *data=(const Sint16*)t.pcm;
        auto get=[&](double p,int c){
            const int f=(int)p, g=SDL_min(f+1,t.end-1);
            return (data[2*f+c]+(data[2*g+c]-data[2*f+c])*(float)(p-f))*(t.gain/32768.f);
        };
        const int fade=t.rate/16;
        const double overlap=t.pos-(t.end-fade);
        l=get(t.pos,0); r=get(t.pos,1);
        if (id!=Intro && overlap>=0) {
            float mix=(float)(overlap/fade);
            l+=(get(t.first+overlap,0)-l)*mix;
            r+=(get(t.first+overlap,1)-r)*mix;
        }
        t.pos+=(double)t.rate/AUDIO_RATE;
        if (id==Intro) {
            ++introFrames;
            if (t.pos>=t.end) t.pos=t.end-1;
        } else if (t.pos>=t.end) t.pos+=t.first+fade-t.end;
    }
    bool ended=false;
    int menu=Original;
    void mix(float &l,float &r) {
        if (to==Intro && tracks[Intro].pos>=tracks[Intro].end-tracks[Intro].rate*.8) {
            ended=true; select(menu);
        }
        float a=l,b=r;
        sample(to,l,r);
        if (remaining) {
            sample(from,a,b);
            float weight=(float)remaining--/Fade;
            l+=(a-l)*weight; r+=(b-r)*weight;
        }
    }
} bus;
void clearMusic() {
    for (auto &t:bus.tracks) SDL_free(t.pcm);
    bus=Bus{};
}
bool openingEnabled() {
    const char *s=SDL_getenv("SDW_VR_TITLE_OPENING");
    return !s || SDL_strcmp(s,"0");
}
} // namespace
void Music_MarkBuffer(bool mark) { musicBuffer=mark; }
bool Music_Available() { scan(); return complete; }
int Music_Forced() {
    const char *v=SDL_getenv("SDW_VR_REMASTERED_AUDIO");
    return !v?-1:!SDL_strcmp(v,"0")?0:!SDL_strcmp(v,"1")?1:-1;
}
void Music_Update(int clip,bool wheel,bool prompt)
{
    if (!g_options.vr) return;
    if (started && (!wheel || !prompt)) finished=true;
    if (!s_stream) return;
    scan();
    int id=clip-104;
    const int forced=Music_Forced();
    bool use=forced<0?Options_Extra(VX_MUSIC)!=0:forced!=0;
    int game=complete && use && id>=0 && id<Intro?id:Original;
    int menu=openingEnabled() && assets[Jungle].frames?Jungle:Original;
    bool opening=wheel && openingEnabled() && !finished && prompt;
    int target=wheel?(opening?(assets[Intro].frames?Intro:Original):menu):game;
    // Load only the requested track and the next side of the opening dissolve.
    auto ensure=[](int i) {
        if (i<0 || bus.tracks[i].pcm) return i;
        Track track=load(i);
        if (!track.pcm) { assets[i]={}; if(i!=Intro) complete=false; return Original; }
        SDL_LockAudioStream(s_stream);
        bus.tracks[i]=track;
        SDL_UnlockAudioStream(s_stream);
        return i;
    };
    if (wheel) {
        menu=ensure(menu);
        if (!opening) target=menu;
    }
    // After the one-shot ends never reload its retired PCM while waiting.
    if (opening && started) {
        SDL_LockAudioStream(s_stream);
        const bool ended=bus.ended;
        SDL_UnlockAudioStream(s_stream);
        if (ended) target=menu;
        else if (!hasIntro) target=Original;
    }
    target=ensure(target);
    SDL_LockAudioStream(s_stream);
    bus.menu=menu;
    if (opening && !started) { started=true; hasIntro=target==Intro; startTime=SDL_GetTicks(); }
    if (opening && bus.ended) target=menu;
    if (opening && bus.to==Intro && target!=Intro) bus.ended=true;
    const bool changed=target!=bus.to;
    bus.select(target,target==Intro || (!wheel && bus.to==Intro));
    Uint8 *retired[14]={};
    for (int i=0;i<14;i++) {
        if (i==bus.to || (bus.remaining && i==bus.from) || (wheel && i==menu)) continue;
        retired[i]=bus.tracks[i].pcm;
        bus.tracks[i]={};
    }
    SDL_UnlockAudioStream(s_stream);
    if (changed) SDL_Log("POLISH-004 clip=%d wheel=%d target=%s",clip,wheel,
                         target<0?"original":masters[target].name);
    for (auto *p:retired) if(p) SDL_free(p);
}
double Music_TitleSeconds()
{
    if (!openingEnabled() || finished) return -1;
    const char *capture=SDL_getenv("SDW_VR_OPENING_CAPTURE_MS");
    if (capture && SDL_getenv("SDW_VR_OPTIONS_SELF_TEST")) return SDL_atof(capture)/1000.;
    if (!started) {
        if (s_stream) return 0;
        started=true; startTime=SDL_GetTicks();
    }
    if (s_stream) {
        SDL_LockAudioStream(s_stream);
        const bool active=bus.to==Intro;
        const Uint64 elapsed=SDL_GetTicksNS()-bus.blockTime;
        const Uint64 played=bus.blockStart+(Uint64)(elapsed*(AUDIO_RATE/1.e9));
        const Sint64 frames=(Sint64)SDL_min(bus.introFrames,played);
        const int queued=SDL_max(0,SDL_GetAudioStreamQueued(s_stream))/(2*sizeof(float));
        SDL_UnlockAudioStream(s_stream);
        if (active && (frames || SDL_GetTicks()-startTime<1500))
            return (double)SDL_max((Sint64)0,frames-queued)/AUDIO_RATE;
    }
    return (SDL_GetTicks()-startTime)/1000.;
}

// Offline test of the actual decoder and per-sample bus (isolated from the device).
bool Music_Test()
{
    scan();
    if (!complete || !assets[Intro].frames) return false;
    Bus test;
    bool ok=true;
    for (int i=0;i<14 && ok;i++) {
        Track &t=test.tracks[i];
        t=load(i);
        if (!t.pcm) { ok=false; break; }
        test.select(i,true);
        if (i==Intro) break;
        t.pos=t.end-t.rate/16-1.;
        float prev=0;
        for (int j=0;j<AUDIO_RATE/16+5;j++) {
            float l=0,r=0;
            test.mix(l,r);
            if (SDL_fabsf(l)>.821f || SDL_fabsf(r)>.821f) ok=false;
            if (j==AUDIO_RATE/16+1 && SDL_fabsf(prev-l)>.35f) ok=false;
            prev=l;
        }
        if (t.pos<t.first || t.pos>t.first+t.rate/8) ok=false;
        if (i!=Jungle) { SDL_free(t.pcm); t={}; }
    }
    if (ok) {
        float l=0,r=0;
        for (int i=0;i<395577;i++) test.mix(l,r);
        ok=test.introFrames==395577 && SDL_fabs(test.tracks[Intro].pos-430560.)<.01;
        test.select(Jungle);
        for (int i=0;i<Fade;i++) test.mix(l,r);
        ok=ok && !test.remaining && test.to==Jungle;
        test.select(Original);
        for (int i=0;i<Fade;i++) { l=r=.3f; test.mix(l,r); }
        l=r=.3f; test.mix(l,r);
        ok=ok && l==.3f && r==.3f;
        test.select(Intro,true);
        test.menu=Jungle;
        test.tracks[Intro].pos=test.tracks[Intro].end-1;
        test.mix(l,r);
        ok=ok && test.ended && test.to==Jungle;
    }
    for (auto &t:test.tracks) SDL_free(t.pcm);
    return ok;
}

// Runs through the real level music buffer and SDL callback with a dummy device.
bool Music_LiveTest()
{
    if (!s_stream || !started || !assets[Intro].frames || !assets[Jungle].frames) return false;
    const bool skip=SDL_getenv("SDW_VR_TEST_SKIP")!=nullptr;
    Uint64 deadline=SDL_GetTicks()+14000;
    while (Music_TitleSeconds()<(skip?.25:8.970) && SDL_GetTicks()<deadline) SDL_Delay(2);
    SDL_LockAudioStream(s_stream);
    Uint64 samples=bus.introFrames;
    SDL_UnlockAudioStream(s_stream);
    SDL_Log("POLISH-004 live opening: %llu mixer frames, clock %.5f",(unsigned long long)samples,Music_TitleSeconds());
    if (skip ? (samples<11025 || samples>22050) : (samples<395577 || samples>405000)) return false;
    Music_Update(108,true,false);
    SDL_Delay(950);
    SDL_LockAudioStream(s_stream);
    bool ok=bus.to==Jungle && !bus.remaining && bus.tracks[Jungle].pos>0;
    const auto junglePosition=bus.tracks[Jungle].pos;
    SDL_UnlockAudioStream(s_stream);
    Music_Update(108,true,true);
    if (!ok || Music_TitleSeconds()>=0) return false;
    Music_Update(108,false,false);
    SDL_LockAudioStream(s_stream);
    ok=bus.to==(complete && Music_Forced()==1?Jungle:Original);
    SDL_Log("Classic opening test Jungle frames=%llu original=%d", (unsigned long long)junglePosition, bus.to==Original);
    SDL_UnlockAudioStream(s_stream);
    return ok;
}
