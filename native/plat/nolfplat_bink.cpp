// nolfplat_bink.cpp -- the movies (Movies/*.bik): a Binkw32.dll of our own,
// with FFmpeg's Bink decoders behind it.
//
// The engine loads "Binkw32.dll" and calls thirteen functions of it
// (src/engine/lithtech/binkvideo.cpp); what it expects of each is told in
// src/modern/binkw32/binkw32.c, the Windows build's, which this follows. The
// differences: the sound goes into the platform layer's mixer, and the
// picture is made RGB here, so that FFmpeg's scaler is not needed.
//
// Built with NOLF_BINK (FFmpeg found); without it there is no such module, and
// the game goes past its movies as it does without the DLL.

#include "nolfplat.h"
#include "nolfplat_bink.h"

#ifndef NOLF_BINK

void* plat_Bink(const char*) { return NULL; }
bool  plat_HasBink() { return false; }
void  bink_Mix(float*, int, int) {}

#else

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
}
#include <chrono>
#include <mutex>
#include <string>
#include <vector>
#if defined(__LP64__) || defined(_WIN64)
#include "../host/low.h"
#else
#define low_calloc calloc
#define low_free   free
#endif

struct Player;

// What the engine sees: it reads the first four.
struct Bink {
    uint32_t Width, Height, Frames, FrameNum;       // FrameNum: 1 is the first
    uint32_t nPlayer;                               // of s_Players
};

struct Player {
    bool             bUsed;
    AVFormatContext* pFormat;
    AVCodecContext*  pVideo;
    AVPacket*        pPacket;
    AVFrame*         pFrame;
    int              nStream;
    uint32_t         nDecoded;                      // frames so far; pFrame is the last
    bool             bEnd;
    double           fRate;                         // frames a second
    bool             bStarted;
    std::chrono::steady_clock::time_point Start;    // when the first frame was shown
    std::vector<int16_t> Sound;                     // the whole track
    int              nChannels, nHz;
    double           fAt;                           // where it plays, in samples
    bool             bPlaying;
};
static Player     s_Players[4];
static std::mutex s_Lock;                           // for what bink_Mix reads
static uint32_t   s_nTrack;

static double Elapsed(const Player& p)
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - p.Start).count();
}

// ---- the file, or the movie in the program ----------------------------------------------------------
//
// "Movies\\GenWorld" is this project's own logo, the last of those at the
// start. native/media/intro.webm, where there was one when this was built, is
// in the program (NOLF_INTRO): there is no file for the player to copy.

#ifdef NOLF_INTRO
__asm__(
#ifdef _WIN32
    ".section .rdata,\"dr\"\n"
#else
    ".pushsection .rodata\n"
#endif
    ".balign 16\n"
    ".globl nolf_intro\nnolf_intro:\n.incbin \"" NOLF_INTRO "\"\n"
    ".globl nolf_introend\nnolf_introend:\n.byte 0\n"
#ifdef _WIN32
    ".text\n");
#else
    ".popsection\n");
#endif
extern "C" const uint8_t nolf_intro[] __attribute__((visibility("hidden")));
extern "C" const uint8_t nolf_introend[] __attribute__((visibility("hidden")));

static int ReadIntro(void* pAt, uint8_t* pBuf, int n)
{
    int64_t& nAt = *(int64_t*)pAt;
    int64_t nLeft = nolf_introend - nolf_intro - nAt;
    if (nLeft <= 0)
        return AVERROR_EOF;
    if (n > nLeft)
        n = (int)nLeft;
    memcpy(pBuf, nolf_intro + nAt, n);
    nAt += n;
    return n;
}
static int64_t SeekIntro(void* pAt, int64_t n, int nFrom)
{
    int64_t nSize = nolf_introend - nolf_intro;
    if (nFrom & AVSEEK_SIZE)
        return nSize;
    n += nFrom == SEEK_CUR ? *(int64_t*)pAt : nFrom == SEEK_END ? nSize : 0;
    return n < 0 || n > nSize ? -1 : (*(int64_t*)pAt = n);
}
#endif

static bool IsIntro(const char* pPath)
{
    const char* p = strrchr(pPath, '/');
    return !strncasecmp(p ? p + 1 : pPath, "genworld", 8);
}

static int OpenMovie(AVFormatContext** pp, const char* pPath)
{
    if (!IsIntro(pPath))
        return avformat_open_input(pp, pPath, NULL, NULL);
#ifdef NOLF_INTRO
    int64_t* pAt = (int64_t*)av_mallocz(sizeof(int64_t));
    uint8_t* pBuf = (uint8_t*)av_malloc(32768);
    *pp = avformat_alloc_context();
    (*pp)->pb = avio_alloc_context(pBuf, 32768, 0, pAt, ReadIntro, NULL, SeekIntro);
    AVIOContext* pIO = (*pp)->pb;
    int r = avformat_open_input(pp, NULL, NULL, NULL);
    if (r < 0)                          // (the format is freed, not this)
    {
        av_freep(&pIO->buffer);
        av_free(pIO->opaque);
        avio_context_free(&pIO);
    }
    return r;
#else
    return -1;
#endif
}

static void CloseMovie(AVFormatContext** pp)
{
    AVIOContext* pIO = *pp && ((*pp)->flags & AVFMT_FLAG_CUSTOM_IO) ? (*pp)->pb : NULL;
    avformat_close_input(pp);
    if (pIO)
    {
        av_freep(&pIO->buffer);
        av_free(pIO->opaque);
        avio_context_free(&pIO);
    }
}

// ---- the sound ------------------------------------------------------------------------------------

static bool AddSound(const AVFrame* f, std::vector<int16_t>* pOut)
{
    int c = f->ch_layout.nb_channels, n = f->nb_samples;
    bool bPlanar = av_sample_fmt_is_planar((AVSampleFormat)f->format) != 0;
    AVSampleFormat eKind = av_get_packed_sample_fmt((AVSampleFormat)f->format);
    if (eKind != AV_SAMPLE_FMT_FLT && eKind != AV_SAMPLE_FMT_S16)
        return false;
    size_t o = pOut->size();
    pOut->resize(o + (size_t)n * c);
    for (int i = 0; i < n; i++)
        for (int k = 0; k < c; k++)
        {
            const uint8_t* p = f->extended_data[bPlanar ? k : 0];
            int at = bPlanar ? i : i * c + k;
            int16_t v;
            if (eKind == AV_SAMPLE_FMT_FLT)
            {
                float x = ((const float*)p)[at];
                v = (int16_t)((x < -1 ? -1 : x > 1 ? 1 : x) * 32767);
            }
            else
                v = ((const int16_t*)p)[at];
            (*pOut)[o++] = v;
        }
    return true;
}

static AVCodecContext* OpenCodec(AVStream* s)
{
    const AVCodec* pCodec = avcodec_find_decoder(s->codecpar->codec_id);
    AVCodecContext* c = pCodec ? avcodec_alloc_context3(pCodec) : NULL;
    if (c && (avcodec_parameters_to_context(c, s->codecpar) < 0 || avcodec_open2(c, pCodec, NULL) < 0))
        avcodec_free_context(&c);
    return c;
}

// The whole track, at the start: a few megabytes.
static void OpenSound(Player* p, const char* pPath, uint32_t nTrack)
{
    AVFormatContext* f = NULL;
    if (OpenMovie(&f, pPath) < 0)
        return;
    int nStream = -1;
    uint32_t nSeen = 0;
    for (unsigned i = 0; i < f->nb_streams && nStream < 0; i++)
        if (f->streams[i]->codecpar->codec_type == AVMEDIA_TYPE_AUDIO && nSeen++ == nTrack)
            nStream = (int)i;
    AVCodecContext* c = nStream >= 0 ? OpenCodec(f->streams[nStream]) : NULL;
    AVPacket* k = av_packet_alloc();
    AVFrame* fr = av_frame_alloc();
    std::vector<int16_t> pcm;
    for (bool bEnd = false; c && k && fr && !bEnd;)
    {
        bEnd = av_read_frame(f, k) < 0;
        if (bEnd || k->stream_index == nStream)
        {
            avcodec_send_packet(c, bEnd ? NULL : k);
            while (avcodec_receive_frame(c, fr) == 0)
            {
                p->nHz = fr->sample_rate;
                p->nChannels = fr->ch_layout.nb_channels;
                if (!AddSound(fr, &pcm))
                    bEnd = true;
            }
        }
        av_packet_unref(k);
    }
    av_frame_free(&fr);
    av_packet_free(&k);
    avcodec_free_context(&c);
    CloseMovie(&f);
    if (p->nHz > 0 && (p->nChannels == 1 || p->nChannels == 2))
        p->Sound.swap(pcm);
}

void bink_Mix(float* pMix, int nFrames, int nRate)
{
    std::lock_guard<std::mutex> lock(s_Lock);
    for (Player& p : s_Players)
    {
        if (!p.bUsed || !p.bPlaying)
            continue;
        size_t n = p.Sound.size() / p.nChannels;
        double fStep = (double)p.nHz / nRate;
        for (int i = 0; i < nFrames; i++, p.fAt += fStep)
        {
            size_t a = (size_t)p.fAt;
            if (a + 1 >= n)
            {
                p.bPlaying = false;
                break;
            }
            float t = (float)(p.fAt - (double)a);
            for (int c = 0; c < 2; c++)
            {
                int k = p.nChannels == 2 ? c : 0;
                float x = p.Sound[a * p.nChannels + k], y = p.Sound[(a + 1) * p.nChannels + k];
                pMix[i * 2 + c] += (x + (y - x) * t) / 32768.0f;
            }
        }
    }
}

// ---- the picture ------------------------------------------------------------------------------------

// Decodes on to frame FrameNum; at the end the last one stays.
static void Decode(Player* p, uint32_t nFrame)
{
    while (p->nDecoded < nFrame)
    {
        int r = avcodec_receive_frame(p->pVideo, p->pFrame);
        if (r == 0)
        {
            p->nDecoded++;
            continue;
        }
        if (r != AVERROR(EAGAIN) || p->bEnd)
            return;
        if (av_read_frame(p->pFormat, p->pPacket) < 0)
        {
            p->bEnd = true;
            avcodec_send_packet(p->pVideo, NULL);
            continue;
        }
        if (p->pPacket->stream_index == p->nStream)
            avcodec_send_packet(p->pVideo, p->pPacket);
        av_packet_unref(p->pPacket);
    }
}

static inline int Clip(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

// 4:2:0 to a surface's rows. eSurface: BINKSURFACE32 and its fellows.
static void ToRGB(const AVFrame* f, uint8_t* pOut, int nPitch, int nHeight, int eSurface)
{
    // BT.601, in 65536ths; the studio range unless the file says full
    bool bFull = f->color_range == AVCOL_RANGE_JPEG;
    int ky = bFull ? 65536 : 76309, y0 = bFull ? 0 : 16;
    int krv = bFull ? 91881 : 104597, kgu = bFull ? 22554 : 25675, kgv = bFull ? 46802 : 53279;
    int kbu = bFull ? 116130 : 132201;
    for (int y = 0; y < nHeight; y++, pOut += nPitch)
    {
        const uint8_t* py = f->data[0] + y * f->linesize[0];
        const uint8_t* pu = f->data[1] + (y >> 1) * f->linesize[1];
        const uint8_t* pv = f->data[2] + (y >> 1) * f->linesize[2];
        for (int x = 0; x < f->width; x++)
        {
            int l = (py[x] - y0) * ky + 32768, u = pu[x >> 1] - 128, v = pv[x >> 1] - 128;
            int r = Clip((l + krv * v) >> 16), g = Clip((l - kgu * u - kgv * v) >> 16), b = Clip((l + kbu * u) >> 16);
            if (eSurface == 3)
                ((uint32_t*)pOut)[x] = 0xFF000000u | (uint32_t)r << 16 | (uint32_t)g << 8 | (uint32_t)b;
            else if (eSurface == 4)
                ((uint32_t*)pOut)[x] = 0xFF000000u | (uint32_t)b << 16 | (uint32_t)g << 8 | (uint32_t)r;
            else if (eSurface == 9)
                ((uint16_t*)pOut)[x] = (uint16_t)(r >> 3 << 10 | g >> 3 << 5 | b >> 3);
            else
                ((uint16_t*)pOut)[x] = (uint16_t)(r >> 3 << 11 | g >> 2 << 5 | b >> 3);
        }
    }
}

// ---- the calls ---------------------------------------------------------------------------------------

static void Free(Player* p)
{
    av_frame_free(&p->pFrame);
    av_packet_free(&p->pPacket);
    avcodec_free_context(&p->pVideo);
    CloseMovie(&p->pFormat);
    std::lock_guard<std::mutex> lock(s_Lock);
    p->Sound = std::vector<int16_t>();
    p->bPlaying = p->bUsed = false;
}

static Player* Of(void* pBink) { return pBink ? &s_Players[((Bink*)pBink)->nPlayer] : NULL; }

void* plat_BinkOpen(const char* pName, unsigned int nFlags)
{
    uint32_t nTrack = s_nTrack;
    s_nTrack = 0;
    Player* p = NULL;
    for (Player& q : s_Players)
        if (!q.bUsed)
            p = &q;
    if (!p || !pName)
        return NULL;
    std::string path = plat_Path(pName);
    p->pFormat = NULL, p->pVideo = NULL, p->pPacket = NULL, p->pFrame = NULL;
    p->nDecoded = 0;
    p->bEnd = p->bStarted = p->bPlaying = false;
    p->nChannels = p->nHz = 0;
    p->fAt = 0;
    p->bUsed = true;
    av_log_set_level(AV_LOG_QUIET);
    int r = OpenMovie(&p->pFormat, path.c_str());
    p->nStream = r < 0 ? -1 : av_find_best_stream(p->pFormat, AVMEDIA_TYPE_VIDEO, -1, -1, NULL, 0);
    AVStream* s = p->nStream >= 0 ? p->pFormat->streams[p->nStream] : NULL;
    p->pVideo = s ? OpenCodec(s) : NULL;
    p->pPacket = av_packet_alloc();
    p->pFrame = av_frame_alloc();
    Bink* b = (Bink*)low_calloc(1, sizeof(Bink));
    if (!p->pVideo || !p->pPacket || !p->pFrame || !b)
    {
        plat_Log("nolf: movie %s: %s", pName, r < 0 ? "no such file" : "cannot be played");
        low_free(b);
        Free(p);
        return NULL;
    }
    // (the demuxer's unit of time is a frame)
    p->fRate = s->time_base.num > 0 && s->time_base.den > 0 ? (double)s->time_base.den / s->time_base.num : 15.0;
    if (IsIntro(path.c_str()) && s->avg_frame_rate.num > 0 && s->avg_frame_rate.den > 0)
        p->fRate = (double)s->avg_frame_rate.num / s->avg_frame_rate.den;     // (not this one's)
    b->Width = (uint32_t)s->codecpar->width;
    b->Height = (uint32_t)s->codecpar->height;
    b->Frames = (uint32_t)(s->nb_frames > 0 ? s->nb_frames : s->duration > 0 ? s->duration : 1);
    if (IsIntro(path.c_str()))
        b->Frames = (uint32_t)(p->pFormat->duration * p->fRate / AV_TIME_BASE + 0.5);
    b->FrameNum = 1;
    b->nPlayer = (uint32_t)(p - s_Players);
    if (!((nFlags & 0x4000) && nTrack == 0xFFFFFFFF))           // BINKSNDTRACK, of track -1: silent
        OpenSound(p, path.c_str(), (nFlags & 0x4000) ? nTrack : 0);
    Decode(p, 1);
    plat_Log("nolf: movie %s: %ux%u, %u frames at %.1f, sound %d Hz", pName, b->Width, b->Height, b->Frames, p->fRate,
        p->Sound.empty() ? 0 : p->nHz);
    return b;
}

void plat_BinkClose(void* pBink)
{
    if (Player* p = Of(pBink))
    {
        Free(p);
        low_free(pBink);
    }
}

// Whether it is too early for frame FrameNum. The first asking starts the
// clock, and the sound.
int plat_BinkWait(void* pBink)
{
    Player* p = Of(pBink);
    if (!p)
        return 0;
    if (!p->bStarted)
    {
        std::lock_guard<std::mutex> lock(s_Lock);
        p->bStarted = true;
        p->Start = std::chrono::steady_clock::now();
        p->bPlaying = !p->Sound.empty();
        return 0;
    }
    return Elapsed(*p) < (((Bink*)pBink)->FrameNum - 1) / p->fRate;
}

int plat_BinkDoFrame(void* pBink)
{
    if (Player* p = Of(pBink))
        Decode(p, ((Bink*)pBink)->FrameNum);
    return 0;
}

// On to the next frame, or to the one due now when the game has fallen behind;
// never past Frames - 1, where the engine sees that it is over.
void plat_BinkNextFrame(void* pBink)
{
    Bink* b = (Bink*)pBink;
    Player* p = Of(pBink);
    if (!p)
        return;
    if (b->FrameNum < b->Frames)
        b->FrameNum++;
    if (p->bStarted)
    {
        uint32_t nDue = (uint32_t)(Elapsed(*p) * p->fRate) + 1;
        if (nDue > b->Frames - 1)
            nDue = b->Frames - 1;
        if (nDue > b->FrameNum)
            b->FrameNum = nDue;
    }
}

int plat_BinkCopyToBuffer(void* pBink, void* pDest, int nPitch, unsigned int nHeight, unsigned int x, unsigned int y,
    unsigned int nFlags)
{
    Player* p = Of(pBink);
    int eSurface = nFlags & 15;
    if (!p || !pDest || (eSurface != 3 && eSurface != 4 && eSurface != 9 && eSurface != 10))
        return 0;
    Decode(p, ((Bink*)pBink)->FrameNum);
    if (!p->nDecoded || !p->pFrame->data[0])
        return 0;
    int h = p->pFrame->height;
    if (nHeight && (int)(nHeight - y) < h)
        h = (int)(nHeight - y);
    ToRGB(p->pFrame, (uint8_t*)pDest + (int)y * nPitch + x * (eSurface < 8 ? 4 : 2), nPitch, h, eSurface);
    return 0;
}

void plat_BinkSetSoundTrack(unsigned int n) { s_nTrack = n; }
int  plat_BinkSetSoundSystem(void*, void*) { return 1; }
int  plat_BinkOpenSound(void*) { return 1; }
int  plat_BinkIsSoftwareCursor(void*, void*) { return 0; }
int  plat_BinkCheckCursor(void*, int, int, int, int) { return 0; }
void plat_BinkRestoreCursor(int) {}

bool plat_HasBink() { return true; }

#if !defined(__LP64__) && !defined(_WIN64)
void* plat_Bink(const char* pProc)
{
    static const struct { const char* pName; void* pFn; } s_List[] = {
#define BINK(name, bytes, fn) { "_" #name "@" #bytes, (void*)fn },
#include "nolfplat_bink.inc"
#undef BINK
    };
    for (const auto& e : s_List)
        if (!strcmp(e.pName, pProc))
            return e.pFn;
    return NULL;
}
#endif

#endif
