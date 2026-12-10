#include "platform/winuser_compat.h"

#include "platform/asset_manager.h"
#include "platform/file_io.h"

#include <SDL3_image/SDL_image.h>
#include <ctype.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define MCIWNDM_SETPALETTE (WM_USER + 127)
#define MCIWNDM_PLAY 0x806
#define MCIWNDM_STOP 0x808
#define MCI_FRAME_TIMER 0x4d43
#define STATWIN_ASSET_DIR "statwin_sdl"

typedef struct MciWindowState {
  struct MciWindowState *next;
  HWND window;
  IMG_AnimationDecoder *decoder;
  SDL_Surface *frame;
  SDL_AudioStream *audio_stream;
  SDL_AudioSpec audio_spec;
  Uint8 *audio_buffer;
  Uint32 audio_length;
  uint64_t deadline;
  int playing;
  int finished;
  /* Original AVI clips (Microsoft Video 1, 16-bit) when no .webp exists. */
  struct AviClip *avi;
  int avi_next_frame;
} MciWindowState;

static MciWindowState *g_mci_windows;

static MciWindowState *find_mci_window(HWND window)
{
  MciWindowState *state;
  for (state = g_mci_windows; state; state = state->next) {
    if (state->window == window)
      return state;
  }
  return NULL;
}

static void unlink_mci_window(MciWindowState *state)
{
  MciWindowState **cursor = &g_mci_windows;
  while (*cursor) {
    if (*cursor == state) {
      *cursor = state->next;
      return;
    }
    cursor = &(*cursor)->next;
  }
}

static void paint_mci_frame(HWND window, MciWindowState *state)
{
  SDL_Surface *converted;
  HDC dc;
  if (!state || !state->frame)
    return;
  converted = SDL_ConvertSurface(state->frame, SDL_PIXELFORMAT_ARGB8888);
  if (!converted)
    return;
  dc = GetDC(window);
  shandalar_dc_blit_argb8888(dc, (const uint32_t *)converted->pixels,
                             converted->pitch, converted->w, converted->h);
  ReleaseDC(window, dc);
  SDL_DestroySurface(converted);
  /* Frames are drawn outside WM_PAINT; have the compositor pick them up. */
  shandalar_window_content_changed(window);
}

static void stop_mci_audio(MciWindowState *state)
{
  if (state && state->audio_stream) {
    SDL_DestroyAudioStream(state->audio_stream);
    state->audio_stream = NULL;
  }
}

static void play_mci_audio(MciWindowState *state)
{
  if (!state || !state->audio_buffer || state->audio_length == 0)
    return;
  stop_mci_audio(state);
  state->audio_stream =
      SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
                                &state->audio_spec, NULL, NULL);
  if (!state->audio_stream)
    return;
  if (!SDL_PutAudioStreamData(state->audio_stream, state->audio_buffer,
                              (int)state->audio_length) ||
      !SDL_FlushAudioStream(state->audio_stream) ||
      !SDL_ResumeAudioStreamDevice(state->audio_stream))
    stop_mci_audio(state);
}


/* ---- Original AVI clips ---------------------------------------------------
 * Game data that has not been converted to .webp (e.g. Manalink's DuelArt
 * coin toss) holds Microsoft Video 1 ("CRAM"/"MSVC") 16-bit AVIs with PCM
 * sound. Decode those directly. */

typedef struct AviClip {
  Uint8 *data;
  size_t size;
  int width;
  int height;
  Uint32 frame_ms;
  size_t *frame_offsets;
  Uint32 *frame_sizes;
  int frame_count;
  int frame_capacity;
  Uint16 *pixels; /* RGB555, top-down; Video 1 frames update it in place */
  SDL_AudioSpec audio_spec;
  Uint8 *audio;
  Uint32 audio_length;
  Uint32 audio_capacity;
} AviClip;

static Uint32 avi_u32(const Uint8 *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((Uint32)p[3] << 24); }
static Uint16 avi_u16(const Uint8 *p) { return (Uint16)(p[0] | (p[1] << 8)); }

static void avi_free(AviClip *clip)
{
  if (!clip)
    return;
  SDL_free(clip->data);
  free(clip->frame_offsets);
  free(clip->frame_sizes);
  free(clip->pixels);
  free(clip->audio);
  free(clip);
}

static void avi_add_frame(AviClip *clip, size_t offset, Uint32 size)
{
  if (clip->frame_count == clip->frame_capacity) {
    int capacity = clip->frame_capacity ? clip->frame_capacity * 2 : 64;
    size_t *offsets = (size_t *)realloc(clip->frame_offsets, sizeof(size_t) * capacity);
    Uint32 *sizes = (Uint32 *)realloc(clip->frame_sizes, sizeof(Uint32) * capacity);
    if (offsets) clip->frame_offsets = offsets;
    if (sizes) clip->frame_sizes = sizes;
    if (!offsets || !sizes)
      return;
    clip->frame_capacity = capacity;
  }
  clip->frame_offsets[clip->frame_count] = offset;
  clip->frame_sizes[clip->frame_count] = size;
  ++clip->frame_count;
}

static void avi_add_audio(AviClip *clip, const Uint8 *bytes, Uint32 size)
{
  if (clip->audio_length + size > clip->audio_capacity) {
    Uint32 capacity = clip->audio_capacity ? clip->audio_capacity : 65536;
    Uint8 *audio;
    while (capacity < clip->audio_length + size)
      capacity *= 2;
    audio = (Uint8 *)realloc(clip->audio, capacity);
    if (!audio)
      return;
    clip->audio = audio;
    clip->audio_capacity = capacity;
  }
  memcpy(clip->audio + clip->audio_length, bytes, size);
  clip->audio_length += size;
}

/* Walk a list of RIFF chunks, descending into LIST/RIFF. */
static int avi_walk(AviClip *clip, size_t start, size_t end, int *video_ok,
                    int *audio_stream, int *stream_index)
{
  size_t at = start;
  while (at + 8 <= end) {
    const Uint8 *chunk = clip->data + at;
    Uint32 size = avi_u32(chunk + 4);
    size_t body = at + 8;
    if (body + size > clip->size)
      size = (Uint32)(clip->size - body);
    if (!memcmp(chunk, "LIST", 4) || !memcmp(chunk, "RIFF", 4)) {
      if (size >= 4)
        avi_walk(clip, body + 4, body + size, video_ok, audio_stream, stream_index);
    } else if (!memcmp(chunk, "avih", 4) && size >= 4) {
      clip->frame_ms = avi_u32(clip->data + body) / 1000;
    } else if (!memcmp(chunk, "strh", 4) && size >= 8) {
      ++*stream_index;
      if (!memcmp(clip->data + body, "auds", 4))
        *audio_stream = *stream_index;
    } else if (!memcmp(chunk, "strf", 4)) {
      const Uint8 *f = clip->data + body;
      if (*audio_stream == *stream_index && size >= 16) {
        if (avi_u16(f) == 1) { /* WAVE_FORMAT_PCM */
          clip->audio_spec.channels = avi_u16(f + 2);
          clip->audio_spec.freq = (int)avi_u32(f + 4);
          clip->audio_spec.format = avi_u16(f + 14) == 8 ? SDL_AUDIO_U8 : SDL_AUDIO_S16LE;
        }
      } else if (*stream_index == 0 && size >= 20) {
        const Uint32 compression = avi_u32(f + 16);
        clip->width = (int)avi_u32(f + 4);
        clip->height = (int)avi_u32(f + 8);
        if (clip->height < 0)
          clip->height = -clip->height;
        *video_ok = avi_u16(f + 14) == 16 &&
                    (!memcmp(f + 16, "CRAM", 4) || !memcmp(f + 16, "MSVC", 4) ||
                     !memcmp(f + 16, "cram", 4) || !memcmp(f + 16, "msvc", 4)) &&
                    compression != 0;
      }
    } else if (chunk[2] == 'd' && (chunk[3] == 'c' || chunk[3] == 'b') &&
               chunk[0] == '0' && chunk[1] == '0') {
      avi_add_frame(clip, body, size);
    } else if (chunk[2] == 'w' && chunk[3] == 'b' && clip->audio_spec.freq &&
               chunk[0] == '0' && chunk[1] == '0' + *audio_stream) {
      avi_add_audio(clip, clip->data + body, size);
    }
    at = body + size + (size & 1);
  }
  return 1;
}

static AviClip *avi_open(const char *path)
{
  SDL_IOStream *io = shandalar_open_file_io(path, "rb");
  AviClip *clip;
  int video_ok = 0;
  int audio_stream = -1;
  int stream_index = -1;
  if (!io)
    return NULL;
  clip = (AviClip *)calloc(1, sizeof(*clip));
  if (!clip) {
    SDL_CloseIO(io);
    return NULL;
  }
  clip->data = (Uint8 *)SDL_LoadFile_IO(io, &clip->size, true);
  if (!clip->data || clip->size < 12 || memcmp(clip->data, "RIFF", 4) ||
      memcmp(clip->data + 8, "AVI ", 4)) {
    avi_free(clip);
    return NULL;
  }
  avi_walk(clip, 12, clip->size, &video_ok, &audio_stream, &stream_index);
  if (!video_ok || clip->width <= 0 || clip->height <= 0 || clip->frame_count == 0 ||
      (clip->width & 3) || (clip->height & 3)) {
    avi_free(clip);
    return NULL;
  }
  if (!clip->frame_ms)
    clip->frame_ms = 67;
  clip->pixels = (Uint16 *)calloc((size_t)clip->width * clip->height, sizeof(Uint16));
  if (!clip->pixels) {
    avi_free(clip);
    return NULL;
  }
  return clip;
}

/* Microsoft Video 1, 16-bit: 4x4 blocks, bottom-up, with skip, fill,
 * 2-color and 8-color (quadrant) blocks; unchanged blocks keep the
 * previous frame. */
static void avi_decode_msvc16(AviClip *clip, const Uint8 *in, Uint32 size)
{
  const int blocks_wide = clip->width / 4;
  const int blocks_high = clip->height / 4;
  int total_blocks = blocks_wide * blocks_high;
  int skip_blocks = 0;
  Uint32 at = 0;
  for (int block_y = blocks_high - 1; block_y >= 0; --block_y) {
    for (int block_x = 0; block_x < blocks_wide; ++block_x) {
      Uint16 colors[8];
      Uint16 flags;
      Uint8 byte_a, byte_b;
      /* Top-down rows of this block, written bottom row first. */
      Uint16 *block = clip->pixels + (size_t)(block_y * 4) * clip->width + block_x * 4;
      if (skip_blocks) {
        --skip_blocks;
        --total_blocks;
        continue;
      }
      if (at + 2 > size)
        return;
      byte_a = in[at];
      byte_b = in[at + 1];
      at += 2;
      if (byte_a == 0 && byte_b == 0 && total_blocks == 0)
        return;
      if ((byte_b & 0xfc) == 0x84) {
        skip_blocks = ((byte_b - 0x84) << 8) + byte_a - 1;
      } else if (byte_b < 0x80) {
        flags = (Uint16)((byte_b << 8) | byte_a);
        if (at + 4 > size)
          return;
        colors[0] = avi_u16(in + at);
        colors[1] = avi_u16(in + at + 2);
        at += 4;
        if (colors[0] & 0x8000) {
          if (at + 12 > size)
            return;
          for (int i = 2; i < 8; ++i, at += 2)
            colors[i] = avi_u16(in + at);
          for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x, flags >>= 1)
              block[(3 - y) * clip->width + x] =
                  colors[((y & 2) << 1) + (x & 2) + ((flags & 1) ^ 1)];
        } else {
          for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x, flags >>= 1)
              block[(3 - y) * clip->width + x] = colors[(flags & 1) ^ 1];
        }
      } else {
        const Uint16 color = (Uint16)((byte_b << 8) | byte_a);
        for (int y = 0; y < 4; ++y)
          for (int x = 0; x < 4; ++x)
            block[y * clip->width + x] = color;
      }
      --total_blocks;
    }
  }
}

/* Decode frame index into a new ARGB8888 surface. */
static SDL_Surface *avi_frame_surface(AviClip *clip, int index)
{
  SDL_Surface *surface;
  if (index < 0 || index >= clip->frame_count)
    return NULL;
  if (clip->frame_sizes[index])
    avi_decode_msvc16(clip, clip->data + clip->frame_offsets[index], clip->frame_sizes[index]);
  surface = SDL_CreateSurface(clip->width, clip->height, SDL_PIXELFORMAT_ARGB8888);
  if (!surface)
    return NULL;
  for (int y = 0; y < clip->height; ++y) {
    Uint32 *row = (Uint32 *)((Uint8 *)surface->pixels + (size_t)y * surface->pitch);
    const Uint16 *source = clip->pixels + (size_t)y * clip->width;
    for (int x = 0; x < clip->width; ++x) {
      const Uint16 c = source[x];
      const Uint32 r = (c >> 10) & 31, g = (c >> 5) & 31, b = c & 31;
      row[x] = 0xff000000u | ((r << 3 | r >> 2) << 16) | ((g << 3 | g >> 2) << 8) | (b << 3 | b >> 2);
    }
  }
  return surface;
}

static int advance_mci_frame(HWND window, MciWindowState *state, uint64_t now)
{
  SDL_Surface *frame = NULL;
  uint64_t duration = 0;
  if (!state || state->finished)
    return 0;
  if (state->avi) {
    frame = avi_frame_surface(state->avi, state->avi_next_frame);
    if (frame) {
      ++state->avi_next_frame;
      duration = state->avi->frame_ms;
    }
  } else if (!IMG_GetAnimationDecoderFrame(state->decoder, &frame, &duration)) {
    frame = NULL;
  }
  if (!frame) {
    state->finished = 1;
    state->playing = 0;
    KillTimer(window, MCI_FRAME_TIMER);
    return 0;
  }
  SDL_DestroySurface(state->frame);
  state->frame = frame;
  state->deadline = now + (duration ? duration : 67);
  paint_mci_frame(window, state);
  return 1;
}

static LRESULT CALLBACK mci_window_proc(HWND window, UINT message,
                                        WPARAM wparam, LPARAM lparam)
{
  MciWindowState *state = find_mci_window(window);
  switch (message) {
  case MCIWNDM_SETPALETTE:
    if (state) {
      HDC dc = GetDC(window);
      SelectPalette(dc, (HPALETTE)wparam, FALSE);
      ReleaseDC(window, dc);
      paint_mci_frame(window, state);
    }
    return 0;
  case MCIWNDM_PLAY:
    if (state && !state->finished) {
      state->playing = 1;
      play_mci_audio(state);
      SetTimer(window, MCI_FRAME_TIMER, 10, NULL);
    }
    return 0;
  case MCIWNDM_STOP:
    if (state) {
      state->playing = 0;
      stop_mci_audio(state);
      KillTimer(window, MCI_FRAME_TIMER);
    }
    return 0;
  case WM_TIMER:
    if (state && wparam == MCI_FRAME_TIMER && state->playing &&
        SDL_GetTicks() >= state->deadline)
      advance_mci_frame(window, state, SDL_GetTicks());
    return 0;
  case WM_PAINT:
    {
      PAINTSTRUCT paint;
      BeginPaint(window, &paint);
      paint_mci_frame(window, state);
      EndPaint(window, &paint);
    }
    return 0;
  case WM_LBUTTONDOWN:
  case WM_RBUTTONDOWN:
    SendMessageA(GetParent(window), WM_PARENTNOTIFY, message, lparam);
    return 0;
  case WM_DESTROY:
    if (state) {
      KillTimer(window, MCI_FRAME_TIMER);
      stop_mci_audio(state);
      SDL_free(state->audio_buffer);
      state->audio_buffer = NULL;
      unlink_mci_window(state);
      SDL_DestroySurface(state->frame);
      if (state->decoder)
        IMG_CloseAnimationDecoder(state->decoder);
      avi_free(state->avi);
      free(state);
    }
    return 0;
  default:
    return DefWindowProcA(window, message, wparam, lparam);
  }
}

HWND MCIWndCreateA(HWND parent, HINSTANCE instance, DWORD style,
                   LPCSTR filename)
{
  static int registered;
  char asset_name[260];
  char asset_path[1024];
  char audio_name[260];
  char audio_path[1024];
  char *base;
  char *extension;
  SDL_IOStream *io;
  MciWindowState *state;
  uint64_t duration = 0;
  HWND window;
  WNDCLASSA window_class;

  if (!registered) {
    memset(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = mci_window_proc;
    window_class.hInstance = instance;
    window_class.lpszClassName = "ShandalarMCIWindow";
    if (!RegisterClassA(&window_class))
      return NULL;
    registered = 1;
  }
  if (!filename)
    return NULL;

  base = strrchr(filename, '\\');
  if (!base)
    base = strrchr(filename, '/');
  base = base ? base + 1 : (char *)filename;
  SDL_snprintf(asset_name, sizeof(asset_name), "%s/%s",
               STATWIN_ASSET_DIR, base);
  extension = strrchr(asset_name, '.');
  if (extension)
    SDL_strlcpy(extension, ".webp",
                sizeof(asset_name) - (size_t)(extension - asset_name));
  else
    SDL_strlcat(asset_name, ".webp", sizeof(asset_name));
  for (char *p = asset_name; *p; ++p)
    *p = (char)tolower((unsigned char)*p);

  /* The stream layer checks the mod before fetching a missing base asset. */
  if (!shandalar_assets_join_path(asset_path, sizeof(asset_path), asset_name))
    return NULL;
  io = shandalar_open_file_io(asset_path, "rb");
  if (!io) {
    /* No converted clip: play the original AVI if it is Video 1. */
    AviClip *clip = avi_open(filename);
    if (!clip)
      return NULL;
    state = (MciWindowState *)calloc(1, sizeof(*state));
    if (!state) {
      avi_free(clip);
      return NULL;
    }
    state->avi = clip;
    state->frame = avi_frame_surface(clip, 0);
    state->avi_next_frame = 1;
    if (!state->frame) {
      avi_free(clip);
      free(state);
      return NULL;
    }
    state->deadline = SDL_GetTicks() + clip->frame_ms;
    if (clip->audio && clip->audio_length && clip->audio_spec.freq) {
      state->audio_spec = clip->audio_spec;
      state->audio_buffer = (Uint8 *)SDL_malloc(clip->audio_length);
      if (state->audio_buffer) {
        memcpy(state->audio_buffer, clip->audio, clip->audio_length);
        state->audio_length = clip->audio_length;
      }
    }
    goto create_window;
  }
  state = (MciWindowState *)calloc(1, sizeof(*state));
  if (!state) {
    SDL_CloseIO(io);
    return NULL;
  }
  state->decoder = IMG_CreateAnimationDecoder_IO(io, true, "WEBP");
  if (!state->decoder ||
      !IMG_GetAnimationDecoderFrame(state->decoder, &state->frame, &duration)) {
    if (state->decoder)
      IMG_CloseAnimationDecoder(state->decoder);
    free(state);
    return NULL;
  }
  state->deadline = SDL_GetTicks() + (duration ? duration : 67);
  SDL_strlcpy(audio_name, asset_name, sizeof(audio_name));
  extension = strrchr(audio_name, '.');
  if (extension)
    SDL_strlcpy(extension, ".wav",
                sizeof(audio_name) - (size_t)(extension - audio_name));
  else
    SDL_strlcat(audio_name, ".wav", sizeof(audio_name));
  if (shandalar_assets_join_path(audio_path, sizeof(audio_path), audio_name)) {
    io = shandalar_open_file_io(audio_path, "rb");
    if (io)
      SDL_LoadWAV_IO(io, true, &state->audio_spec, &state->audio_buffer,
                     &state->audio_length);
  }

create_window:
  window = CreateWindowExA(0, "ShandalarMCIWindow", "", style,
                           0, 0, state->frame->w, state->frame->h,
                           parent, NULL, instance, NULL);
  if (!window) {
    SDL_DestroySurface(state->frame);
    SDL_free(state->audio_buffer);
    if (state->decoder)
      IMG_CloseAnimationDecoder(state->decoder);
    avi_free(state->avi);
    free(state);
    return NULL;
  }
  state->window = window;
  state->next = g_mci_windows;
  g_mci_windows = state;
  paint_mci_frame(window, state);
  return window;
}
