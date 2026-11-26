#include "player/withdrawal.h"

#include <math.h>

#include "raylib.h"
#include "raymath.h"
#include "core/render.h"
#include "core/ui.h"
#include "core/util.h"

#define LINE_SHOW_TIME       3.0f
#define LINE_FADE_TIME       0.3f
#define LINE_FONT_H          0.028f
#define LINE_Y_FRAC          0.72f
#define LINE_SHAKE_FONT      0.07f
#define TEXT_SPACING_DIV     10
#define LINE_BOX_PAD_X_H     0.013f
#define LINE_BOX_PAD_Y_H     0.0074f
#define LINE_BOX_ALPHA       0.55f
#define LINE_INTERVAL_JITTER 1.0f

#define CRAVING_BELOW       0.6f
#define TWEAKING_BELOW      0.35f
#define HALLUCINATING_BELOW 0.15f

#define GLITCH_SWAP_PCT      6
#define GLITCH_RED_PCT       40
#define GLITCH_JITTER_X_FONT 0.1f
#define GLITCH_JITTER_Y_FONT 0.13f
#define GLITCH_FLICKER_RATE  17.0f
#define GLITCH_FLICKER_DUTY  0.3f

#define VIGNETTE_SIZE         0.6f
#define VIGNETTE_BASE_ALPHA   0.5f
#define VIGNETTE_PULSE_ALPHA  0.2f
#define VIGNETTE_PULSE_RATE   3.0f
#define VIGNETTE_MIN_STRENGTH 0.9f
#define VIGNETTE_MAX_EXTRA    0.6f

typedef enum Stage {
    STAGE_CALM,
    STAGE_CRAVING,
    STAGE_TWEAKING,
    STAGE_HALLUCINATING,
    STAGE_RELIEF,
    STAGE_COUNT,
} Stage;

static const char* RELIEF[] = {
    "Ahh... that's the stuff.", "Okay. Okay. I can think again.", "That'll hold me. For now.",
    "Better. Much better.",     "One down. Keep moving.",
};

static const char* CRAVING[] = {
    "I need a smoke.",
    "Where did I leave my pack...",
    "Just one cigarette. That's all I'm asking.",
    "My hands won't stop shaking.",
    "Come on, there's gotta be one around here.",
    "I can smell it. Somebody's smoking somewhere.",
    "Don't think about it. Don't think about it.",
};

static const char* TWEAKING[] = {
    "Why is it so loud in my head?",
    "Stop looking at me. Stop LOOKING at me.",
    "Did that building just move?",
    "My skin is crawling. Actually crawling.",
    "Footsteps. Mine? ...Mine. Probably mine.",
    "Somebody's whispering my name.",
    "The streetlights are blinking at me.",
    "Itchy. Everything is itchy.",
};

static const char* HALLUCINATING[] = {
    "There's someone behind me. Don't turn around.",
    "The walls are breathing.",
    "THEY'RE IN THE FOG. I CAN SEE THEM.",
    "That's not my hand. That's not my hand.",
    "Mum? ...You're not supposed to be here.",
    "The ground is full of teeth.",
    "Who turned the sky off?",
    "What's my name. What's my NAME.",
    "IT'S WATCHING. IT WAS ALWAYS WATCHING.",
    "TTHE FOG IS COMING. THE FOG IS COMING",
};

#define COUNT_OF(a) ((int)(sizeof(a) / sizeof((a)[0])))

static const struct {
    const char** lines;
    int count;
    f32 interval;
} STAGES[STAGE_COUNT] = {
    [STAGE_CALM] = {NULL, 0, 0.0f},
    [STAGE_CRAVING] = {CRAVING, COUNT_OF(CRAVING), 7.0f},
    [STAGE_TWEAKING] = {TWEAKING, COUNT_OF(TWEAKING), 4.5f},
    [STAGE_HALLUCINATING] = {HALLUCINATING, COUNT_OF(HALLUCINATING), 2.5f},
    [STAGE_RELIEF] = {RELIEF, COUNT_OF(RELIEF), 0.0f},
};

static struct {
    Stage stage;
    const char* line;
    Stage lineStage;
    f32 lineAge;
    f32 nextLine;
    int last[STAGE_COUNT];
} s_wd;

typedef struct LinePayload {
    const char* text;
    Stage stage;
    f32 alpha;
} LinePayload;

typedef struct VignettePayload {
    f32 strength;
} VignettePayload;

void withdrawalReset(void) {
    s_wd = (typeof(s_wd)){0};
    for (int i = 0; i < STAGE_COUNT; ++i) {
        s_wd.last[i] = -1;
    }
}

static Stage stageFor(f32 timerFrac) {
    if (timerFrac > CRAVING_BELOW) return STAGE_CALM;
    if (timerFrac > TWEAKING_BELOW) return STAGE_CRAVING;
    if (timerFrac > HALLUCINATING_BELOW) return STAGE_TWEAKING;
    return STAGE_HALLUCINATING;
}

static void say(Stage stage) {
    int count = STAGES[stage].count;
    if (count == 0) {
        return;
    }
    int idx = GetRandomValue(0, count - 1);
    if (idx == s_wd.last[stage] && count > 1) {
        idx = (idx + 1 + GetRandomValue(0, count - 2)) % count;
    }
    s_wd.last[stage] = idx;
    s_wd.line = STAGES[stage].lines[idx];
    s_wd.lineStage = stage;
    s_wd.lineAge = 0.0f;
}

static void scheduleNext(Stage stage) {
    s_wd.nextLine = STAGES[stage].interval + randf(-LINE_INTERVAL_JITTER, LINE_INTERVAL_JITTER);
}

static int jitter(int font, f32 fontFrac) {
    int r = (int)((f32)font * fontFrac);
    return GetRandomValue(-r, r);
}

static void drawPlainLine(const char* text, int x, int y, int font, Color color) {
    DrawText(text, x, y, font, color);
}

static void drawGlitchLine(const char* text, int x, int y, int font, f32 alpha) {
    static const char GLYPHS[] = "#%&@?!";
    f32 t = (f32)GetTime();
    bool redPulse = sinf(t * GLITCH_FLICKER_RATE) > GLITCH_FLICKER_DUTY;
    char ch[2] = {0};
    int len = TextLength(text);
    for (int i = 0; i < len; ++i) {
        if (text[i] == ' ') {
            continue;
        }
        int offset =
            i > 0 ? MeasureText(TextSubtext(text, 0, i), font) + font / TEXT_SPACING_DIV : 0;
        ch[0] = GetRandomValue(0, 100) < GLITCH_SWAP_PCT
                    ? GLYPHS[GetRandomValue(0, (int)sizeof GLYPHS - 2)]
                    : text[i];
        int jx = jitter(font, GLITCH_JITTER_X_FONT);
        int jy = jitter(font, GLITCH_JITTER_Y_FONT);
        Color color = (redPulse && GetRandomValue(0, 100) < GLITCH_RED_PCT) ? RED : WHITE;
        DrawText(ch, x + offset + jx, y + jy, font, Fade(color, alpha));
    }
}

static void drawLineCb(const void* data) {
    const LinePayload* p = data;
    int font = uiFont(LINE_FONT_H);
    int padX = uiPx(LINE_BOX_PAD_X_H);
    int padY = uiPx(LINE_BOX_PAD_Y_H);
    int w = MeasureText(p->text, font);
    int x = (GetScreenWidth() - w) / 2;
    int y = (int)((f32)GetScreenHeight() * LINE_Y_FRAC);

    DrawRectangle(x - padX, y - padY, w + 2 * padX, font + 2 * padY,
                  Fade(BLACK, LINE_BOX_ALPHA * p->alpha));

    switch (p->stage) {
    case STAGE_TWEAKING:
        drawPlainLine(p->text, x + jitter(font, LINE_SHAKE_FONT), y + jitter(font, LINE_SHAKE_FONT),
                      font, Fade(WHITE, p->alpha));
        break;
    case STAGE_HALLUCINATING:
        drawGlitchLine(p->text, x, y, font, p->alpha);
        break;
    default:
        drawPlainLine(p->text, x, y, font, Fade(WHITE, p->alpha));
        break;
    }
}

static void drawVignetteCb(const void* data) {
    const VignettePayload* v = data;
    f32 t = (f32)GetTime();
    f32 a = Clamp((VIGNETTE_BASE_ALPHA + VIGNETTE_PULSE_ALPHA * sinf(t * VIGNETTE_PULSE_RATE)) *
                      v->strength,
                  0.0f, 1.0f);
    Color dark = Fade(BLACK, a);
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();
    int bw = (int)((f32)sw * VIGNETTE_SIZE * 0.5f);
    int bh = (int)((f32)sh * VIGNETTE_SIZE * 0.5f);
    DrawRectangleGradientH(0, 0, bw, sh, dark, BLANK);
    DrawRectangleGradientH(sw - bw, 0, bw, sh, BLANK, dark);
    DrawRectangleGradientV(0, 0, sw, bh, dark, BLANK);
    DrawRectangleGradientV(0, sh - bh, sw, bh, BLANK, dark);
}

void withdrawalUpdate(f32 timerFrac, bool active, f32 dt) {
    if (active) {
        Stage stage = stageFor(timerFrac);
        if (stage > s_wd.stage || s_wd.stage == STAGE_RELIEF) {
            if (stage != STAGE_CALM) {
                say(stage);
            }
            scheduleNext(stage);
        }
        s_wd.stage = stage;

        if (stage != STAGE_CALM) {
            s_wd.nextLine -= dt;
            if (s_wd.nextLine <= 0.0f) {
                say(stage);
                scheduleNext(stage);
            }
        }

        if (stage == STAGE_HALLUCINATING) {
            f32 depth = 1.0f - timerFrac / HALLUCINATING_BELOW;
            VignettePayload v = {VIGNETTE_MIN_STRENGTH + VIGNETTE_MAX_EXTRA * depth};
            drawPush(PASS_SCREEN_FX, drawVignetteCb, &v, sizeof v);
        }
    }

    if (!s_wd.line) {
        return;
    }
    s_wd.lineAge += dt;
    if (s_wd.lineAge >= LINE_SHOW_TIME) {
        s_wd.line = NULL;
        return;
    }
    f32 fadeIn = Clamp(s_wd.lineAge / LINE_FADE_TIME, 0.0f, 1.0f);
    f32 fadeOut = Clamp((LINE_SHOW_TIME - s_wd.lineAge) / LINE_FADE_TIME, 0.0f, 1.0f);
    LinePayload p = {s_wd.line, s_wd.lineStage, fminf(fadeIn, fadeOut)};
    drawPush(PASS_HUD, drawLineCb, &p, sizeof p);
}

void withdrawalOnSmoke(void) {
    say(STAGE_RELIEF);
    s_wd.stage = STAGE_RELIEF;
}
