#include <raylib.h>
#include <raymath.h>
#include "assets_embedded.h"

#include <ctype.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(PLATFORM_ANDROID)
#include <android_native_app_glue.h>
extern struct android_app *GetAndroidApp(void);
#endif

#if defined(EMBED_DESKTOP_ASSETS)
extern const unsigned char _binary_music_menu_mp3_start[];
extern const unsigned char _binary_music_menu_mp3_end[];
extern const unsigned char _binary_music_level1_mp3_start[];
extern const unsigned char _binary_music_level1_mp3_end[];
extern const unsigned char _binary_music_level2_mp3_start[];
extern const unsigned char _binary_music_level2_mp3_end[];
extern const unsigned char _binary_music_hunt_mp3_start[];
extern const unsigned char _binary_music_hunt_mp3_end[];
extern const unsigned char _binary_music_records_mp3_start[];
extern const unsigned char _binary_music_records_mp3_end[];
extern const unsigned char _binary_music_gameover_mp3_start[];
extern const unsigned char _binary_music_gameover_mp3_end[];
extern const unsigned char _binary_background_menu_png_start[];
extern const unsigned char _binary_background_menu_png_end[];
#endif

/* -------------------------------------------------------------------------- */
/* Constants & Configuration                                                  */
/* -------------------------------------------------------------------------- */

#define DEFAULT_WIN_WIDTH  900
#define DEFAULT_WIN_HEIGHT 640
#define MIN_WIN_WIDTH      420
#define MIN_WIN_HEIGHT     480

#define MAP_COLS 19
#define MAP_ROWS 15
#define TOTAL_LEVELS 4

#define MAX_RECORDS 100
#define MAX_NAME_LEN 20
#define MAX_PARTICLES 260
#define MAX_FLOATING_TEXTS 32
#define MAX_GHOSTS 4
#define MAX_BONUS_ITEMS 4
#define MAX_STARS 70

#define PELLET_SCORE 10
#define POWER_BERRY_SCORE 50
#define LEVEL_CLEAR_BASE_SCORE 1000
#define GHOST_SCORE_START 200

/* Speeds in TILES per second (resolution-independent!) */
#define PACMAN_DEFAULT_TILES_PS 4.25f
#define PACMAN_BOOST_TILES_PS   6.10f
#define PACMAN_BOOST_DURATION   7.0f

#define GHOST_BASE_TILES_PS     3.15f
#define GHOST_EATEN_MULT        2.15f
#define GHOST_FRIGHT_MULT       0.56f
#define FRIGHTENED_DURATION     8.5f
#define FRIGHTENED_FLASH_TIME   2.6f

#define BONUS_LIFETIME          14.0f
#define BONUS_RESPAWN_TIME      10.0f
#define READY_DURATION          1.45f
#define DYING_DURATION          1.05f
#define LEVEL_CLEAR_DURATION    1.90f
#define HITSTOP_DURATION        0.075f

#define SAMPLE_RATE 44100

/* -------------------------------------------------------------------------- */
/* Theme Colors                                                               */
/* -------------------------------------------------------------------------- */

typedef struct {
    const char *name;
    Color wallFill;
    Color wallEdge;
    Color wallGlow;
    Color bg;
    Color floor;
    Color pellet;
    Color power;
} MazeTheme;

static const MazeTheme MAZE_THEMES[TOTAL_LEVELS] = {
    {
        "CLASSIC LABYRINTH",
        {12, 20, 62, 255},
        {52, 120, 255, 255},
        {30, 80, 220, 90},
        {5, 7, 18, 255},
        {7, 10, 24, 255},
        {255, 232, 168, 255},
        {255, 195, 70, 255}
    },
    {
        "EMERALD CITADEL",
        {8, 42, 34, 255},
        {40, 220, 155, 255},
        {20, 180, 120, 90},
        {4, 12, 12, 255},
        {6, 17, 16, 255},
        {235, 255, 190, 255},
        {110, 255, 200, 255}
    },
    {
        "SYNTHWAVE VAULTS",
        {36, 14, 62, 255},
        {195, 76, 255, 255},
        {165, 50, 240, 90},
        {10, 5, 18, 255},
        {14, 7, 24, 255},
        {255, 225, 245, 255},
        {255, 110, 220, 255}
    },
    {
        "CRIMSON REACTOR",
        {56, 14, 24, 255},
        {255, 76, 98, 255},
        {230, 45, 70, 90},
        {14, 5, 8, 255},
        {20, 7, 12, 255},
        {255, 228, 185, 255},
        {255, 150, 60, 255}
    }
};

/* -------------------------------------------------------------------------- */
/* Types                                                                      */
/* -------------------------------------------------------------------------- */

typedef enum {
    STATE_MENU,
    STATE_NAME_INPUT,
    STATE_READY,
    STATE_PLAYING,
    STATE_DYING,
    STATE_LEVEL_CLEAR,
    STATE_PAUSED,
    STATE_GAME_OVER,
    STATE_RECORDS
} GameState;

typedef enum {
    GHOST_BLINKY = 0,
    GHOST_PINKY  = 1,
    GHOST_INKY   = 2,
    GHOST_CLYDE  = 3
} GhostType;

typedef enum {
    ITEM_PEPPER   = 1,
    ITEM_APPLE    = 2,
    ITEM_MUSHROOM = 3,
    ITEM_BERRY    = 4
} PowerItemType;

typedef struct {
    char name[MAX_NAME_LEN];
    int score;
    int level;
    char date[20];
} Record;

typedef struct {
    Vector2 pos; /* in tile coordinates! */
    Vector2 vel;
    Color color;
    float size;
    float alpha;
    float life;
    float maxLife;
    bool active;
} Particle;

typedef struct {
    Vector2 pos; /* in tile coordinates! */
    char text[36];
    Color color;
    float timer;
    float maxTimer;
    bool active;
} FloatingText;

typedef struct {
    float x, y;
    float speed;
    float size;
    float phase;
} Star;

typedef struct {
    Vector2 pos; /* Continuous tile coordinates (0..MAP_COLS-1, 0..MAP_ROWS-1) */
    int col;
    int row;
    int targetCol;
    int targetRow;
    int dirX, dirY;
    int nextDirX, nextDirY;
    float speed;
    float boostTimer;
    float mouthPhase;
    float rotation;
    int lives;
    bool crossingTunnel;
    int tunnelExitDir; /* -1 exiting left, +1 exiting right */
    float trailTimer;
} Pacman;

typedef struct {
    GhostType type;
    Vector2 pos; /* Continuous tile coordinates */
    int col;
    int row;
    int spawnCol;
    int spawnRow;
    int targetCol;
    int targetRow;
    int dirX, dirY;
    float baseSpeed;
    float releaseTimer;
    bool inHouse;
    bool isFrightened;
    bool isEaten;
    bool crossingTunnel;
    int tunnelExitDir;
    Color color;
} Ghost;

typedef struct {
    int col;
    int row;
    PowerItemType type;
    bool active;
    float timer;
} PowerItem;

/* Responsive Layout computed every frame from real screen size */
typedef struct {
    float screenW;
    float screenH;
    float safeX;
    float safeY;
    float safeW;
    float safeH;
    bool portrait;
    bool showTouchControls;
    float hudHeight;
    float tileSize;
    float mazeX;
    float mazeY;
    float mazeW;
    float mazeH;
    float uiScale;
    /* Touch D-Pad geometry */
    Rectangle dpadBounds;
    Vector2 dpadCenter;
    float dpadBtnSize;
    float dpadGap;
    Rectangle btnUp;
    Rectangle btnDown;
    Rectangle btnLeft;
    Rectangle btnRight;
    /* HUD mini icon buttons */
    Rectangle btnMute;
    Rectangle btnPause;
} Layout;

/* -------------------------------------------------------------------------- */
/* Map Presets (19x15, verified connected & symmetric)                        */
/* Legend: # wall, . pellet, o power berry, = ghost gate, P pacman,           */
/*         B blinky, I inky, K pinky, C clyde, ' ' empty/tunnel               */
/* -------------------------------------------------------------------------- */

static const char MAP_PRESETS[TOTAL_LEVELS][MAP_ROWS][MAP_COLS + 1] = {
    {
        "###################",
        "#o.......#.......o#",
        "#.##.###.#.###.##.#",
        "#.................#",
        "#.##.#.#####.#.##.#",
        "#....#...B...#....#",
        "####.#.##=##.#.####",
        "    ...#IKC#...    ",
        "####.#.#####.#.####",
        "#........#........#",
        "#.##.###.#.###.##.#",
        "#o.#.....P.....#.o#",
        "##.#.#.#####.#.#.##",
        "#....#...#...#....#",
        "###################"
    },
    {
        "###################",
        "#o.....#...#.....o#",
        "#.####.#.#.#.####.#",
        "#.#.............#.#",
        "#.#.##.#####.##.#.#",
        "#........B........#",
        "###.##.##=##.##.###",
        "   ....#IKC#....   ",
        "###.##.#####.##.###",
        "#.#....#...#....#.#",
        "#.#.##.#.#.#.##.#.#",
        "#...#....P....#...#",
        "#.###.###.###.###.#",
        "#o.......#.......o#",
        "###################"
    },
    {
        "###################",
        "#o..#.........#..o#",
        "#.#.#.###.###.#.#.#",
        "#.#...#.....#...#.#",
        "#.###.#.###.#.###.#",
        "#........B........#",
        "###.##.##=##.##.###",
        "   ....#IKC#....   ",
        "###.##.#####.##.###",
        "#...#.........#...#",
        "#.#.#.#######.#.#.#",
        "#.#......P......#.#",
        "#.#.###.###.###.#.#",
        "#o..#.........#..o#",
        "###################"
    },
    {
        "###################",
        "#o...#...#...#...o#",
        "#.##.#.#.#.#.#.##.#",
        "#......#...#......#",
        "####.#.#####.#.####",
        "#....#...B...#....#",
        "#.##.#.##=##.#.##.#",
        "  .....#IKC#.....  ",
        "#.##.#.#####.#.##.#",
        "#....#.......#....#",
        "####.#.##.##.#.####",
        "#........P........#",
        "#.####.##.##.####.#",
        "#o...#...#...#...o#",
        "###################"
    }
};

static const Color GHOST_COLORS[MAX_GHOSTS] = {
    {255, 59, 78, 255},   /* Blinky - Vivid Red */
    {255, 126, 229, 255}, /* Pinky  - Arcade Pink */
    {42, 232, 255, 255},  /* Inky   - Electric Cyan */
    {255, 160, 48, 255}   /* Clyde  - Bright Orange */
};

/* -------------------------------------------------------------------------- */
/* Global State                                                               */
/* -------------------------------------------------------------------------- */

static Layout layout;
static GameState currentState = STATE_MENU;
static int currentLevel = 0;   /* 0..TOTAL_LEVELS-1 */
static int stageNumber = 1;    /* 1, 2, 3, 4, 5... keeps climbing */
static int score = 0;
static int highScore = 0;
static bool isNewRecord = false;
static int ghostComboScore = GHOST_SCORE_START;
static int ghostsEatenTotal = 0;
static float frightenedTimer = 0.0f;
static float screenShake = 0.0f;
static float hitstopTimer = 0.0f;
static float stateTimer = 0.0f;
static float scatterTimer = 0.0f;
static int scatterPhase = 0;
static bool isScatterMode = true;

static char playerName[MAX_NAME_LEN] = "ARTESHMAN";
static int menuSelection = 0;
static int pauseSelection = 0;
static int gameOverSelection = 0;
static bool audioMuted = false;
static bool applicationRunning = true;

static Record records[MAX_RECORDS];
static int recordCount = 0;
static char recordsPath[512] = "records.txt";

static Pacman pacman;
static Ghost ghosts[MAX_GHOSTS];
static PowerItem bonusItems[MAX_BONUS_ITEMS];
static Particle particles[MAX_PARTICLES];
static FloatingText floatingTexts[MAX_FLOATING_TEXTS];
static Star stars[MAX_STARS];

static int totalPellets = 0;
static int pelletsRemaining = 0;
static char activeMap[MAP_ROWS][MAP_COLS + 1];
static int playerSpawnCol = 9;
static int playerSpawnRow = 11;
static int ghostGateCol = 9;
static int ghostGateRow = 6;
static int ghostHouseHomeCol = 9;
static int ghostHouseHomeRow = 7;

/* Swipe tracking + subtle visual feedback */
static bool swipeActive = false;
static Vector2 swipeStart = {0, 0};
static Vector2 swipeFeedbackPos = {0, 0};
static int swipeFeedbackDirX = 0;
static int swipeFeedbackDirY = 0;
static float swipeFeedbackTimer = 0.0f;

/* Embedded crisp 128x128 RGBA icons (always available, even standalone!) */
static Texture2D texHeart = {0};
static Texture2D texPower = {0};
static Texture2D texPepper = {0};
static Texture2D texApple = {0};
static Texture2D texBerry = {0};
static Texture2D texMushroom = {0};
static Texture2D texBackground = {0};

typedef enum {
    TRACK_NONE = -1,
    TRACK_MENU = 0,
    TRACK_LEVEL1,
    TRACK_LEVEL2,
    TRACK_HUNT,
    TRACK_RECORDS,
    TRACK_GAMEOVER,
    TRACK_COUNT
} MusicTrackId;

/* Music & Procedural Retro SFX */
static Music musicTracks[TRACK_COUNT];
static unsigned char *trackData[TRACK_COUNT];
static bool trackLoaded[TRACK_COUNT];
static MusicTrackId activeTrack = TRACK_NONE;

static Sound sfxChompA = {0};
static Sound sfxChompB = {0};
static Sound sfxPower = {0};
static Sound sfxEatGhost = {0};
static Sound sfxBonus = {0};
static Sound sfxExtraLife = {0};
static Sound sfxHazard = {0};
static Sound sfxDeath = {0};
static Sound sfxClear = {0};
static Sound sfxReady = {0};
static Sound sfxClick = {0};
static bool hasAudioDevice = false;
static bool chompToggle = false;

/* -------------------------------------------------------------------------- */
/* Helpers                                                                    */
/* -------------------------------------------------------------------------- */

static int WrapCol(int col) {
    if (col < 0) return MAP_COLS - 1;
    if (col >= MAP_COLS) return 0;
    return col;
}

static bool IsInsideMap(int col, int row) {
    return row >= 0 && row < MAP_ROWS && col >= 0 && col < MAP_COLS;
}

static bool IsWalkableForPacman(int col, int row) {
    if (row < 0 || row >= MAP_ROWS) return false;
    if (col < 0 || col >= MAP_COLS) return true; /* wrap tunnel */
    char t = activeMap[row][col];
    return t != '#' && t != '=';
}

static bool IsWalkableForGhost(int col, int row, bool allowGate) {
    if (row < 0 || row >= MAP_ROWS) return false;
    if (col < 0 || col >= MAP_COLS) return true; /* wrap tunnel */
    char t = activeMap[row][col];
    if (t == '#') return false;
    if (t == '=' && !allowGate) return false;
    return true;
}

static bool IsOpposite(int ax, int ay, int bx, int by) {
    return (ax == -bx && ay == -by) && (ax != 0 || ay != 0);
}

static float TileDistSq(float ax, float ay, float bx, float by) {
    float dx = ax - bx;
    float dy = ay - by;
    return dx * dx + dy * dy;
}

static float TileDist(float ax, float ay, float bx, float by) {
    return sqrtf(TileDistSq(ax, ay, bx, by));
}

static void SanitizeName(char *name) {
    size_t len = strlen(name);
    size_t out = 0;
    for (size_t i = 0; i < len && out < MAX_NAME_LEN - 1; ++i) {
        unsigned char c = (unsigned char)name[i];
        if (isalnum(c) || c == '_' || c == '-') {
            name[out++] = (char)toupper(c);
        } else if (c == ' ' && out > 0 && name[out - 1] != '_') {
            name[out++] = '_';
        }
    }
    while (out > 0 && name[out - 1] == '_') out--;
    name[out] = '\0';
}

static void GetDateString(char *buffer, size_t size) {
    time_t now = time(NULL);
    struct tm localTime = {0};
    struct tm *ti = localtime(&now);
    if (ti) localTime = *ti;
    strftime(buffer, size, "%Y-%m-%d", &localTime);
}

static void DrawTextFitted(const char *text, int cx, int y, int desiredSize, int maxWidth, Color color) {
    int size = desiredSize;
    if (size < 10) size = 10;
    int w = MeasureText(text, size);
    while (w > maxWidth && size > 10) {
        size--;
        w = MeasureText(text, size);
    }
    DrawText(text, cx - w / 2, y, size, color);
}

static void DrawTextLeftFitted(const char *text, int x, int y, int desiredSize, int maxWidth, Color color) {
    int size = desiredSize;
    if (size < 10) size = 10;
    int w = MeasureText(text, size);
    while (w > maxWidth && size > 10) {
        size--;
        w = MeasureText(text, size);
    }
    DrawText(text, x, y, size, color);
}

static void UpdateTouchEdge(void);
static bool touchJustPressed = false;
static Vector2 touchJustPressedPos = {0, 0};
static int prevTouchCount = 0;

static void UpdateTouchEdge(void) {
    int tc = GetTouchPointCount();
    touchJustPressed = false;
    if (tc > 0 && prevTouchCount == 0) {
        touchJustPressed = true;
        touchJustPressedPos = GetTouchPosition(0);
    }
    prevTouchCount = tc;
}

static bool IsPointPressedInRect(Rectangle r) {
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), r)) {
        return true;
    }
    if (touchJustPressed && CheckCollisionPointRec(touchJustPressedPos, r)) {
        return true;
    }
    return false;
}

static Vector2 TileToScreen(Vector2 tilePos) {
    return (Vector2){
        layout.mazeX + (tilePos.x + 0.5f) * layout.tileSize,
        layout.mazeY + (tilePos.y + 0.5f) * layout.tileSize
    };
}

static Vector2 GridToScreen(int col, int row) {
    return (Vector2){
        layout.mazeX + (col + 0.5f) * layout.tileSize,
        layout.mazeY + (row + 0.5f) * layout.tileSize
    };
}

/* -------------------------------------------------------------------------- */
/* Procedural Retro Arcade Audio Synthesizer                                  */
/* -------------------------------------------------------------------------- */

static Sound BuildToneSound(float f0, float f1, float duration, float volume, int waveType) {
    Sound s = {0};
    if (!hasAudioDevice) return s;

    int frames = (int)(SAMPLE_RATE * duration);
    if (frames < 64) frames = 64;

    short *data = (short *)calloc((size_t)frames, sizeof(short));
    if (!data) return s;

    float phase = 0.0f;
    for (int i = 0; i < frames; ++i) {
        float t = (float)i / (float)frames;
        float freq = f0 + (f1 - f0) * t;
        phase += freq / (float)SAMPLE_RATE;
        if (phase >= 1.0f) phase -= 1.0f;

        float sample = 0.0f;
        if (waveType == 0) {
            sample = sinf(phase * 2.0f * PI);
        } else if (waveType == 1) {
            sample = (phase < 0.5f) ? 0.7f : -0.7f;
        } else {
            sample = 2.0f * fabsf(2.0f * phase - 1.0f) - 1.0f;
        }

        /* Smooth attack & decay envelope to prevent clicks */
        float env = 1.0f;
        if (t < 0.06f) env = t / 0.06f;
        else if (t > 0.70f) env = (1.0f - t) / 0.30f;

        float val = sample * env * volume;
        if (val > 1.0f) val = 1.0f;
        if (val < -1.0f) val = -1.0f;
        data[i] = (short)(val * 32767.0f);
    }

    Wave w = {0};
    w.frameCount = (unsigned int)frames;
    w.sampleRate = SAMPLE_RATE;
    w.sampleSize = 16;
    w.channels = 1;
    w.data = data;

    s = LoadSoundFromWave(w);
    UnloadWave(w);
    return s;
}

static Sound BuildMelodySound(const float *freqs, const float *durs, int count, float volume, int waveType) {
    Sound s = {0};
    if (!hasAudioDevice) return s;

    int totalFrames = 0;
    for (int i = 0; i < count; ++i) totalFrames += (int)(SAMPLE_RATE * durs[i]);
    if (totalFrames < 64) return s;

    short *data = (short *)calloc((size_t)totalFrames, sizeof(short));
    if (!data) return s;

    int cursor = 0;
    float phase = 0.0f;
    for (int n = 0; n < count; ++n) {
        int frames = (int)(SAMPLE_RATE * durs[n]);
        float freq = freqs[n];
        for (int i = 0; i < frames && cursor < totalFrames; ++i, ++cursor) {
            float t = (float)i / (float)frames;
            if (freq > 1.0f) {
                phase += freq / (float)SAMPLE_RATE;
                if (phase >= 1.0f) phase -= 1.0f;
                float sample = (waveType == 1)
                    ? ((phase < 0.5f) ? 0.65f : -0.65f)
                    : (waveType == 2 ? (2.0f * fabsf(2.0f * phase - 1.0f) - 1.0f) : sinf(phase * 2.0f * PI));
                float env = 1.0f;
                if (t < 0.08f) env = t / 0.08f;
                else if (t > 0.72f) env = (1.0f - t) / 0.28f;
                data[cursor] = (short)(sample * env * volume * 32767.0f);
            } else {
                data[cursor] = 0;
            }
        }
    }

    Wave w = {0};
    w.frameCount = (unsigned int)totalFrames;
    w.sampleRate = SAMPLE_RATE;
    w.sampleSize = 16;
    w.channels = 1;
    w.data = data;

    s = LoadSoundFromWave(w);
    UnloadWave(w);
    return s;
}

static void InitSynthSFX(void) {
    if (!hasAudioDevice) return;
    sfxChompA = BuildToneSound(290.0f, 520.0f, 0.07f, 0.18f, 2);
    sfxChompB = BuildToneSound(500.0f, 260.0f, 0.07f, 0.18f, 2);
    sfxPower = BuildMelodySound(
        (const float[]){330, 440, 554, 659, 880},
        (const float[]){0.06f, 0.06f, 0.06f, 0.07f, 0.12f}, 5, 0.24f, 1);
    sfxEatGhost = BuildToneSound(300.0f, 1250.0f, 0.22f, 0.28f, 1);
    sfxBonus = BuildMelodySound(
        (const float[]){523, 659, 784, 1046},
        (const float[]){0.055f, 0.055f, 0.055f, 0.11f}, 4, 0.24f, 2);
    sfxExtraLife = BuildMelodySound(
        (const float[]){523, 659, 784, 1046, 1318},
        (const float[]){0.06f, 0.06f, 0.06f, 0.07f, 0.18f}, 5, 0.26f, 1);
    sfxHazard = BuildToneSound(220.0f, 95.0f, 0.28f, 0.30f, 1);
    sfxDeath = BuildMelodySound(
        (const float[]){660, 622, 587, 523, 466, 392, 311, 220},
        (const float[]){0.08f, 0.08f, 0.08f, 0.09f, 0.09f, 0.10f, 0.12f, 0.22f}, 8, 0.24f, 2);
    sfxClear = BuildMelodySound(
        (const float[]){523, 659, 784, 659, 784, 1046, 1318},
        (const float[]){0.09f, 0.09f, 0.09f, 0.08f, 0.09f, 0.12f, 0.30f}, 7, 0.24f, 1);
    sfxReady = BuildMelodySound(
        (const float[]){392, 523, 659, 784},
        (const float[]){0.08f, 0.08f, 0.08f, 0.18f}, 4, 0.20f, 2);
    sfxClick = BuildToneSound(720.0f, 960.0f, 0.045f, 0.14f, 2);
}

static void PlaySfx(Sound s) {
    if (hasAudioDevice && !audioMuted && s.frameCount > 0) {
        PlaySound(s);
    }
}

static void UnloadSynthSFX(void) {
    if (!hasAudioDevice) return;
    if (sfxChompA.frameCount) UnloadSound(sfxChompA);
    if (sfxChompB.frameCount) UnloadSound(sfxChompB);
    if (sfxPower.frameCount) UnloadSound(sfxPower);
    if (sfxEatGhost.frameCount) UnloadSound(sfxEatGhost);
    if (sfxBonus.frameCount) UnloadSound(sfxBonus);
    if (sfxExtraLife.frameCount) UnloadSound(sfxExtraLife);
    if (sfxHazard.frameCount) UnloadSound(sfxHazard);
    if (sfxDeath.frameCount) UnloadSound(sfxDeath);
    if (sfxClear.frameCount) UnloadSound(sfxClear);
    if (sfxReady.frameCount) UnloadSound(sfxReady);
    if (sfxClick.frameCount) UnloadSound(sfxClick);
}

/* -------------------------------------------------------------------------- */
/* Records Storage (Desktop + Android Internal Storage)                       */
/* -------------------------------------------------------------------------- */

static void InitStoragePath(void) {
#if defined(PLATFORM_ANDROID)
    struct android_app *app = GetAndroidApp();
    if (app && app->activity && app->activity->internalDataPath) {
        snprintf(recordsPath, sizeof(recordsPath), "%s/records.txt", app->activity->internalDataPath);
        return;
    }
#else
    if (FileExists("records.txt")) {
        snprintf(recordsPath, sizeof(recordsPath), "records.txt");
        return;
    }
    const char *appDir = GetApplicationDirectory();
    if (appDir && appDir[0]) {
        snprintf(recordsPath, sizeof(recordsPath), "%srecords.txt", appDir);
        return;
    }
#endif
    snprintf(recordsPath, sizeof(recordsPath), "records.txt");
}

static int RecordCompare(const void *a, const void *b) {
    const Record *ra = (const Record *)a;
    const Record *rb = (const Record *)b;
    if (ra->score != rb->score) return (rb->score > ra->score) ? 1 : -1;
    if (ra->level != rb->level) return (rb->level > ra->level) ? 1 : -1;
    return strcmp(ra->date, rb->date);
}

static void ParseRecordsBuffer(const char *buffer) {
    if (!buffer) return;
    const char *p = buffer;
    char line[160];

    while (*p && recordCount < MAX_RECORDS) {
        int i = 0;
        while (*p && *p != '\n' && *p != '\r' && i < (int)sizeof(line) - 1) {
            line[i++] = *p++;
        }
        line[i] = '\0';
        while (*p == '\n' || *p == '\r') p++;

        if (line[0] == '\0') continue;

        Record rec = {0};
        char datePartA[20] = {0};
        char datePartB[20] = {0};
        int n = sscanf(line, "%19s %d %d %19s %19s",
                       rec.name, &rec.score, &rec.level, datePartA, datePartB);
        if (n >= 4 && rec.score >= 0) {
            if (n == 5 && datePartB[0] == '-') {
                /* Legacy format: "2025 -01-18" */
                snprintf(rec.date, sizeof(rec.date), "%s%s", datePartA, datePartB);
            } else {
                snprintf(rec.date, sizeof(rec.date), "%s", datePartA);
            }
            SanitizeName(rec.name);
            if (rec.name[0] == '\0') strcpy(rec.name, "PLAYER");
            records[recordCount++] = rec;
        }
    }
}

static void LoadRecords(void) {
    recordCount = 0;
    highScore = 0;

    FILE *f = fopen(recordsPath, "r");
    if (f) {
        fseek(f, 0, SEEK_END);
        long sz = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (sz > 0 && sz < 1024 * 1024) {
            char *buf = (char *)malloc((size_t)sz + 1);
            if (buf) {
                size_t got = fread(buf, 1, (size_t)sz, f);
                buf[got] = '\0';
                ParseRecordsBuffer(buf);
                free(buf);
            }
        }
        fclose(f);
    } else {
        /* First launch (e.g. Android): seed from bundled records.txt asset if available */
        char *assetBuf = LoadFileText("records.txt");
        if (assetBuf) {
            ParseRecordsBuffer(assetBuf);
            UnloadFileText(assetBuf);
        }
    }

    if (recordCount > 0) {
        qsort(records, (size_t)recordCount, sizeof(records[0]), RecordCompare);
        highScore = records[0].score;
    }
}

static void SaveRecord(const char *name, int finalScore, int stage) {
    LoadRecords();
    if (finalScore <= 0) return;

    isNewRecord = (finalScore > highScore);

    char cleanName[MAX_NAME_LEN];
    snprintf(cleanName, sizeof(cleanName), "%s", (name && name[0]) ? name : "PILOT");
    SanitizeName(cleanName);
    if (cleanName[0] == '\0') strcpy(cleanName, "PILOT");

    Record *slot = NULL;
    if (recordCount < MAX_RECORDS) {
        slot = &records[recordCount++];
    } else if (finalScore > records[recordCount - 1].score) {
        slot = &records[recordCount - 1];
    } else {
        return;
    }

    memset(slot, 0, sizeof(*slot));
    snprintf(slot->name, sizeof(slot->name), "%s", cleanName);
    slot->score = finalScore;
    slot->level = stage;
    GetDateString(slot->date, sizeof(slot->date));

    qsort(records, (size_t)recordCount, sizeof(records[0]), RecordCompare);
    if (recordCount > 0) highScore = records[0].score;

    FILE *f = fopen(recordsPath, "w");
    if (f) {
        for (int i = 0; i < recordCount; ++i) {
            fprintf(f, "%s %d %d %s\n",
                    records[i].name, records[i].score, records[i].level, records[i].date);
        }
        fclose(f);
    }
}

/* -------------------------------------------------------------------------- */
/* Visual Effects                                                             */
/* -------------------------------------------------------------------------- */

static void InitStars(void) {
    for (int i = 0; i < MAX_STARS; ++i) {
        stars[i].x = (float)GetRandomValue(0, 1000) / 1000.0f;
        stars[i].y = (float)GetRandomValue(0, 1000) / 1000.0f;
        stars[i].speed = (float)GetRandomValue(8, 30) / 1000.0f;
        stars[i].size = (float)GetRandomValue(1, 3);
        stars[i].phase = (float)GetRandomValue(0, 628) / 100.0f;
    }
}

static void ResetVisualEffects(void) {
    memset(particles, 0, sizeof(particles));
    memset(floatingTexts, 0, sizeof(floatingTexts));
    screenShake = 0.0f;
    hitstopTimer = 0.0f;
}

static void SpawnParticles(Vector2 tilePos, Color color, int count, float tileSpeed) {
    int spawned = 0;
    for (int i = 0; i < MAX_PARTICLES && spawned < count; ++i) {
        if (particles[i].active) continue;
        float angle = (float)GetRandomValue(0, 359) * DEG2RAD;
        float spd = tileSpeed * ((float)GetRandomValue(30, 110) / 100.0f);
        float life = (float)GetRandomValue(28, 58) / 60.0f;
        particles[i].active = true;
        particles[i].pos = tilePos;
        particles[i].vel = (Vector2){cosf(angle) * spd, sinf(angle) * spd};
        particles[i].color = color;
        particles[i].size = (float)GetRandomValue(7, 16) / 100.0f; /* in tile fraction */
        particles[i].life = life;
        particles[i].maxLife = life;
        particles[i].alpha = 1.0f;
        spawned++;
    }
}

static void UpdateParticles(float dt) {
    for (int i = 0; i < MAX_PARTICLES; ++i) {
        if (!particles[i].active) continue;
        particles[i].pos.x += particles[i].vel.x * dt;
        particles[i].pos.y += particles[i].vel.y * dt;
        particles[i].vel.x *= powf(0.18f, dt);
        particles[i].vel.y *= powf(0.18f, dt);
        particles[i].life -= dt;
        particles[i].alpha = fmaxf(0.0f, particles[i].life / particles[i].maxLife);
        if (particles[i].life <= 0.0f) particles[i].active = false;
    }
}

static void DrawParticles(void) {
    for (int i = 0; i < MAX_PARTICLES; ++i) {
        if (!particles[i].active) continue;
        Vector2 p = TileToScreen(particles[i].pos);
        float r = fmaxf(1.5f, particles[i].size * layout.tileSize * particles[i].alpha);
        DrawCircleV(p, r, Fade(particles[i].color, particles[i].alpha));
    }
}

static void AddFloatingText(Vector2 tilePos, const char *text, Color color) {
    for (int i = 0; i < MAX_FLOATING_TEXTS; ++i) {
        if (floatingTexts[i].active) continue;
        floatingTexts[i].active = true;
        floatingTexts[i].pos = tilePos;
        snprintf(floatingTexts[i].text, sizeof(floatingTexts[i].text), "%s", text);
        floatingTexts[i].color = color;
        floatingTexts[i].timer = 1.05f;
        floatingTexts[i].maxTimer = 1.05f;
        return;
    }
}

static void UpdateAndDrawFloatingTexts(float dt, bool update) {
    int fontSize = (int)fmaxf(13.0f, layout.tileSize * 0.44f);
    for (int i = 0; i < MAX_FLOATING_TEXTS; ++i) {
        if (!floatingTexts[i].active) continue;
        if (update) {
            floatingTexts[i].pos.y -= 1.05f * dt;
            floatingTexts[i].timer -= dt;
        }
        float alpha = fmaxf(0.0f, floatingTexts[i].timer / floatingTexts[i].maxTimer);
        Vector2 p = TileToScreen(floatingTexts[i].pos);
        /* Keep popup strictly inside screen bounds */
        int tw = MeasureText(floatingTexts[i].text, fontSize);
        float px = Clamp(p.x - tw * 0.5f, layout.safeX + 4, layout.safeX + layout.safeW - tw - 4);
        float py = Clamp(p.y - fontSize * 0.5f, layout.safeY + 4, layout.safeY + layout.safeH - fontSize - 4);
        DrawText(floatingTexts[i].text, (int)px + 1, (int)py + 1, fontSize, Fade(BLACK, alpha * 0.85f));
        DrawText(floatingTexts[i].text, (int)px, (int)py, fontSize, Fade(floatingTexts[i].color, alpha));
        if (floatingTexts[i].timer <= 0.0f) floatingTexts[i].active = false;
    }
}

/* -------------------------------------------------------------------------- */
/* Responsive Layout Calculator (Portrait & Landscape, Zero Clipping!)        */
/* -------------------------------------------------------------------------- */

static void ComputeLayout(void) {
    layout.screenW = (float)GetScreenWidth();
    layout.screenH = (float)GetScreenHeight();
    if (layout.screenW < 100) layout.screenW = DEFAULT_WIN_WIDTH;
    if (layout.screenH < 100) layout.screenH = DEFAULT_WIN_HEIGHT;

#if defined(PLATFORM_ANDROID)
    /* Clean full-screen swipe anywhere — NO clunky bottom D-Pad! */
    layout.showTouchControls = false;
    layout.safeX = fmaxf(layout.screenW * 0.022f, 10.0f);
    if (layout.screenH >= layout.screenW) {
        /* Portrait: leave clean breathing room for top camera cutout & bottom gesture bar */
        layout.safeY = fmaxf(layout.screenH * 0.042f, 36.0f);
        layout.safeW = layout.screenW - layout.safeX * 2.0f;
        layout.safeH = layout.screenH - layout.safeY - fmaxf(layout.screenH * 0.028f, 24.0f);
    } else {
        /* Landscape: clear side camera cutout & bottom gesture bar */
        layout.safeX = fmaxf(layout.screenW * 0.045f, 36.0f);
        layout.safeY = fmaxf(layout.screenH * 0.028f, 16.0f);
        layout.safeW = layout.screenW - layout.safeX * 2.0f;
        layout.safeH = layout.screenH - layout.safeY - fmaxf(layout.screenH * 0.032f, 18.0f);
    }
#else
    layout.showTouchControls = false;
    layout.safeX = 12.0f;
    layout.safeY = 10.0f;
    layout.safeW = layout.screenW - 24.0f;
    layout.safeH = layout.screenH - 20.0f;
#endif

    layout.portrait = (layout.safeH >= layout.safeW * 1.05f);
    if (layout.portrait) {
        layout.uiScale = Clamp(layout.safeW / 440.0f, 0.78f, 2.8f);
    } else {
        layout.uiScale = Clamp(fminf(layout.safeW / 900.0f, layout.safeH / 640.0f), 0.62f, 2.5f);
    }

    if (layout.portrait) {
        /* Portrait full-screen layout: spacious crisp HUD, full-width maze, clear legend & swipe arena */
        layout.hudHeight = Clamp(layout.safeH * 0.095f, 92.0f, 170.0f);
        float legendReserve = Clamp(layout.safeH * 0.085f, 54.0f, 128.0f);
        float availW = layout.safeW;
        float availH = layout.safeH - layout.hudHeight - legendReserve - 16.0f;
        if (availH < 140.0f) availH = 140.0f;

        float tileW = floorf(availW / (float)MAP_COLS);
        float tileH = floorf(availH / (float)MAP_ROWS);
        layout.tileSize = fmaxf(14.0f, fminf(tileW, tileH));

        layout.mazeW = layout.tileSize * MAP_COLS;
        layout.mazeH = layout.tileSize * MAP_ROWS;
        layout.mazeX = floorf(layout.safeX + (layout.safeW - layout.mazeW) * 0.5f);
        /* Place maze slightly higher than center so thumb swipe space below is huge & natural */
        float extraV = availH - layout.mazeH;
        layout.mazeY = floorf(layout.safeY + layout.hudHeight + 10.0f + extraV * 0.30f);
    } else {
        /* Landscape / Desktop layout: maximize maze height cleanly with balanced HUD & legend */
        layout.hudHeight = Clamp(layout.safeH * 0.125f, 64.0f, 120.0f);
        float footerReserve = Clamp(layout.safeH * 0.072f, 34.0f, 52.0f);
        float availW = layout.safeW;
        float availH = layout.safeH - layout.hudHeight - footerReserve - 8.0f;
        if (availH < 120.0f) availH = 120.0f;

        float tileW = floorf(availW / (float)MAP_COLS);
        float tileH = floorf(availH / (float)MAP_ROWS);
        layout.tileSize = fmaxf(12.0f, fminf(tileW, tileH));

        layout.mazeW = layout.tileSize * MAP_COLS;
        layout.mazeH = layout.tileSize * MAP_ROWS;
        layout.mazeX = floorf(layout.safeX + (layout.safeW - layout.mazeW) * 0.5f);
        layout.mazeY = floorf(layout.safeY + layout.hudHeight + 4.0f + (availH - layout.mazeH) * 0.5f);
    }

    /* Crisp square HUD action buttons (Mute & Pause) with comfortable touch targets */
    float iconSize = Clamp(layout.hudHeight * 0.44f, 34.0f, 68.0f);
    float iconGap = Clamp(iconSize * 0.22f, 8.0f, 14.0f);
    float iconY = layout.safeY + (layout.hudHeight * 0.54f - iconSize) * 0.5f + 2.0f;
    if (iconY < layout.safeY + 6.0f) iconY = layout.safeY + 6.0f;
    layout.btnPause = (Rectangle){layout.safeX + layout.safeW - iconSize - 10.0f, iconY, iconSize, iconSize};
    layout.btnMute  = (Rectangle){layout.btnPause.x - iconSize - iconGap, iconY, iconSize, iconSize};

    layout.dpadBounds = (Rectangle){0, 0, 0, 0};
    layout.btnUp = (Rectangle){0, 0, 0, 0};
    layout.btnDown = (Rectangle){0, 0, 0, 0};
    layout.btnLeft = (Rectangle){0, 0, 0, 0};
    layout.btnRight = (Rectangle){0, 0, 0, 0};
    layout.dpadCenter = (Vector2){0, 0};
    layout.dpadBtnSize = 0.0f;
    layout.dpadGap = 0.0f;
}

/* -------------------------------------------------------------------------- */
/* Map & Entity Initialization                                                */
/* -------------------------------------------------------------------------- */

static bool IsGhostHouseInterior(int col, int row) {
    return (col >= ghostHouseHomeCol - 1 && col <= ghostHouseHomeCol + 1 && row == ghostHouseHomeRow);
}

static Vector2 FindSafeBonusTile(void) {
    for (int attempt = 0; attempt < 400; ++attempt) {
        int c = GetRandomValue(1, MAP_COLS - 2);
        int r = GetRandomValue(1, MAP_ROWS - 2);
        if (!IsWalkableForPacman(c, r)) continue;
        if (IsGhostHouseInterior(c, r)) continue;
        if (c == playerSpawnCol && r == playerSpawnRow) continue;
        if (r == ghostGateRow && abs(c - ghostGateCol) <= 1) continue;

        /* Keep at least 3 tiles away from Pac-Man so hazards never ambush unfairly */
        if (TileDist((float)c, (float)r, pacman.pos.x, pacman.pos.y) < 3.0f) continue;

        bool occupied = false;
        for (int i = 0; i < MAX_BONUS_ITEMS; ++i) {
            if (bonusItems[i].active && bonusItems[i].col == c && bonusItems[i].row == r) {
                occupied = true;
                break;
            }
        }
        if (occupied) continue;

        return (Vector2){(float)c, (float)r};
    }
    return (Vector2){1.0f, 1.0f};
}

static void ResetPacmanPosition(void) {
    pacman.col = playerSpawnCol;
    pacman.row = playerSpawnRow;
    pacman.targetCol = playerSpawnCol;
    pacman.targetRow = playerSpawnRow;
    pacman.pos = (Vector2){(float)playerSpawnCol, (float)playerSpawnRow};
    pacman.dirX = 0;
    pacman.dirY = 0;
    pacman.nextDirX = 0;
    pacman.nextDirY = 0;
    pacman.boostTimer = 0.0f;
    pacman.speed = PACMAN_DEFAULT_TILES_PS;
    pacman.rotation = 0.0f;
    pacman.crossingTunnel = false;
    pacman.tunnelExitDir = 0;
    pacman.trailTimer = 0.0f;
}

static void ResetGhosts(void) {
    float waveSpeedBoost = (float)(stageNumber - 1) * 0.22f;
    float releaseOffsets[MAX_GHOSTS] = {0.0f, 1.5f, 3.8f, 6.2f};

    for (int i = 0; i < MAX_GHOSTS; ++i) {
        Ghost *g = &ghosts[i];
        g->col = g->spawnCol;
        g->row = g->spawnRow;
        g->pos = (Vector2){(float)g->spawnCol, (float)g->spawnRow};
        g->targetCol = g->spawnCol;
        g->targetRow = g->spawnRow;
        g->dirX = (i == GHOST_BLINKY) ? -1 : 0;
        g->dirY = (i == GHOST_BLINKY) ? 0 : -1;
        g->baseSpeed = GHOST_BASE_TILES_PS + waveSpeedBoost;
        if (g->baseSpeed > 5.05f) g->baseSpeed = 5.05f;
        g->isFrightened = false;
        g->isEaten = false;
        g->inHouse = (i != GHOST_BLINKY);
        g->crossingTunnel = false;
        g->tunnelExitDir = 0;
        float rel = releaseOffsets[i] - (stageNumber - 1) * 0.35f;
        g->releaseTimer = fmaxf(0.0f, rel);
        g->color = GHOST_COLORS[i];
    }
}

static void ResetScatterCycle(void) {
    scatterPhase = 0;
    isScatterMode = true;
    scatterTimer = 7.0f;
}

static void LoadLevel(int levelIdx, bool keepLives, bool playSfx) {
    int lives = keepLives ? pacman.lives : 3;
    if (lives <= 0) lives = 3;

    currentLevel = ((levelIdx % TOTAL_LEVELS) + TOTAL_LEVELS) % TOTAL_LEVELS;
    totalPellets = 0;
    pelletsRemaining = 0;
    playerSpawnCol = 9;
    playerSpawnRow = 11;
    ghostGateCol = 9;
    ghostGateRow = 6;
    ghostHouseHomeCol = 9;
    ghostHouseHomeRow = 7;

    for (int i = 0; i < MAX_GHOSTS; ++i) {
        ghosts[i].type = (GhostType)i;
        ghosts[i].spawnCol = 9;
        ghosts[i].spawnRow = (i == 0) ? 5 : 7;
    }

    for (int r = 0; r < MAP_ROWS; ++r) {
        memcpy(activeMap[r], MAP_PRESETS[currentLevel][r], MAP_COLS + 1);
        for (int c = 0; c < MAP_COLS; ++c) {
            char ch = activeMap[r][c];
            if (ch == 'P') {
                playerSpawnCol = c;
                playerSpawnRow = r;
                activeMap[r][c] = ' ';
            } else if (ch == 'B') {
                ghosts[GHOST_BLINKY].spawnCol = c;
                ghosts[GHOST_BLINKY].spawnRow = r;
                activeMap[r][c] = ' ';
            } else if (ch == 'I') {
                ghosts[GHOST_INKY].spawnCol = c;
                ghosts[GHOST_INKY].spawnRow = r;
                ghostHouseHomeRow = r;
                activeMap[r][c] = ' ';
            } else if (ch == 'K') {
                ghosts[GHOST_PINKY].spawnCol = c;
                ghosts[GHOST_PINKY].spawnRow = r;
                ghostHouseHomeCol = c;
                ghostHouseHomeRow = r;
                activeMap[r][c] = ' ';
            } else if (ch == 'C') {
                ghosts[GHOST_CLYDE].spawnCol = c;
                ghosts[GHOST_CLYDE].spawnRow = r;
                activeMap[r][c] = ' ';
            } else if (ch == '=') {
                ghostGateCol = c;
                ghostGateRow = r;
            } else if (ch == '.' || ch == 'o') {
                totalPellets++;
            }
        }
    }
    pelletsRemaining = totalPellets;

    pacman.lives = lives;
    pacman.mouthPhase = 0.0f;
    ResetPacmanPosition();
    ResetGhosts();
    ResetScatterCycle();
    frightenedTimer = 0.0f;
    ghostComboScore = GHOST_SCORE_START;
    ResetVisualEffects();

    /* Initialize bonus items staggered over time */
    for (int i = 0; i < MAX_BONUS_ITEMS; ++i) {
        bonusItems[i].type = (PowerItemType)(i + 1);
        bonusItems[i].active = (i == 0 || i == 3); /* Start with pepper + berry ready */
        bonusItems[i].timer = bonusItems[i].active ? BONUS_LIFETIME : (6.0f + i * 3.5f);
        if (bonusItems[i].active) {
            Vector2 pos = FindSafeBonusTile();
            bonusItems[i].col = (int)pos.x;
            bonusItems[i].row = (int)pos.y;
        }
    }

    stateTimer = READY_DURATION;
    currentState = STATE_READY;
    if (playSfx) PlaySfx(sfxReady);
}

static void StartNewGame(void) {
    score = 0;
    ghostsEatenTotal = 0;
    isNewRecord = false;
    stageNumber = 1;
    pacman.lives = 3;
    LoadLevel(0, false, true);
}

/* -------------------------------------------------------------------------- */
/* Pathfinding & Classic Ghost AI                                             */
/* -------------------------------------------------------------------------- */

static int TileIdx(int c, int r) { return r * MAP_COLS + c; }

static int FindShortestStepDir(int startCol, int startRow, int targetCol, int targetRow,
                               bool allowGate, int forbidDirX, int forbidDirY) {
    static const int DX[4] = {0, -1, 0, 1};
    static const int DY[4] = {-1, 0, 1, 0};

    startCol = WrapCol(startCol);
    targetCol = WrapCol(targetCol);
    targetRow = (int)Clamp((float)targetRow, 0.0f, (float)(MAP_ROWS - 1));

    if (startCol == targetCol && startRow == targetRow) return -1;

    /* Run BFS; prefer not reversing on first step unless no alternative exists */
    for (int pass = 0; pass < 2; ++pass) {
        bool visited[MAP_ROWS][MAP_COLS] = {0};
        int firstDir[MAP_ROWS * MAP_COLS];
        for (int i = 0; i < MAP_ROWS * MAP_COLS; ++i) firstDir[i] = -1;

        int q[MAP_ROWS * MAP_COLS];
        int head = 0, tail = 0;
        int startI = TileIdx(startCol, startRow);
        visited[startRow][startCol] = true;
        q[tail++] = startI;

        while (head < tail) {
            int cur = q[head++];
            int cr = cur / MAP_COLS;
            int cc = cur % MAP_COLS;
            if (cc == targetCol && cr == targetRow) {
                if (firstDir[cur] >= 0) return firstDir[cur];
                break;
            }

            for (int d = 0; d < 4; ++d) {
                if (pass == 0 && cur == startI && DX[d] == forbidDirX && DY[d] == forbidDirY) {
                    continue;
                }
                int nc = WrapCol(cc + DX[d]);
                int nr = cr + DY[d];
                if (nr < 0 || nr >= MAP_ROWS) continue;
                if (!IsWalkableForGhost(nc, nr, allowGate)) continue;
                if (visited[nr][nc]) continue;

                visited[nr][nc] = true;
                int ni = TileIdx(nc, nr);
                firstDir[ni] = (cur == startI) ? d : firstDir[cur];
                q[tail++] = ni;
            }
        }
    }
    return -1;
}

static Vector2 GetNearestWalkableTile(int c, int r) {
    c = WrapCol(c);
    r = (int)Clamp((float)r, 1.0f, (float)(MAP_ROWS - 2));
    if (IsWalkableForGhost(c, r, false)) return (Vector2){(float)c, (float)r};

    for (int rad = 1; rad < 8; ++rad) {
        for (int dr = -rad; dr <= rad; ++dr) {
            for (int dc = -rad; dc <= rad; ++dc) {
                int nc = WrapCol(c + dc);
                int nr = r + dr;
                if (nr >= 1 && nr < MAP_ROWS - 1 && IsWalkableForGhost(nc, nr, false)) {
                    return (Vector2){(float)nc, (float)nr};
                }
            }
        }
    }
    return (Vector2){(float)pacman.col, (float)pacman.row};
}

static Vector2 GetGhostTargetTile(const Ghost *g) {
    /* 1. Eaten eyes return to ghost house center */
    if (g->isEaten) {
        return (Vector2){(float)ghostHouseHomeCol, (float)ghostHouseHomeRow};
    }

    /* 2. Leaving the ghost house: go straight to the tile above the gate */
    if (g->inHouse) {
        return (Vector2){(float)ghostGateCol, (float)(ghostGateRow - 1)};
    }

    /* 3. Scatter mode: each ghost retreats to its assigned maze corner */
    if (isScatterMode && !g->isFrightened) {
        switch (g->type) {
            case GHOST_BLINKY: return GetNearestWalkableTile(MAP_COLS - 2, 1);
            case GHOST_PINKY:  return GetNearestWalkableTile(1, 1);
            case GHOST_INKY:   return GetNearestWalkableTile(MAP_COLS - 2, MAP_ROWS - 2);
            case GHOST_CLYDE:  return GetNearestWalkableTile(1, MAP_ROWS - 2);
        }
    }

    /* 4. Chase Mode — authentic arcade personalities */
    switch (g->type) {
        case GHOST_BLINKY:
            /* Direct relentless chaser */
            return (Vector2){(float)pacman.col, (float)pacman.row};

        case GHOST_PINKY: {
            /* Ambusher: targets 4 tiles ahead of Pac-Man */
            int tc = pacman.col + pacman.dirX * 4;
            int tr = pacman.row + pacman.dirY * 4;
            return GetNearestWalkableTile(tc, tr);
        }

        case GHOST_INKY: {
            /* Pincer vector: double the vector from Blinky to 2 tiles ahead of Pac-Man */
            int aheadC = pacman.col + pacman.dirX * 2;
            int aheadR = pacman.row + pacman.dirY * 2;
            int vecC = aheadC - ghosts[GHOST_BLINKY].col;
            int vecR = aheadR - ghosts[GHOST_BLINKY].row;
            int tc = ghosts[GHOST_BLINKY].col + vecC * 2;
            int tr = ghosts[GHOST_BLINKY].row + vecR * 2;
            return GetNearestWalkableTile(tc, tr);
        }

        case GHOST_CLYDE: {
            /* Shy/patrol: chases if > 7 tiles away, retreats to bottom-left if close */
            float d = TileDist(g->pos.x, g->pos.y, pacman.pos.x, pacman.pos.y);
            if (d > 7.0f) return (Vector2){(float)pacman.col, (float)pacman.row};
            return GetNearestWalkableTile(1, MAP_ROWS - 2);
        }
    }
    return (Vector2){(float)pacman.col, (float)pacman.row};
}

static void ChooseGhostNextMove(Ghost *g) {
    static const int DX[4] = {0, -1, 0, 1};
    static const int DY[4] = {-1, 0, 1, 0};

    bool allowGate = (g->isEaten || g->inHouse);
    int forbidX = -g->dirX;
    int forbidY = -g->dirY;

    int chosenDir = -1;

    if (g->isFrightened && !g->inHouse && !g->isEaten) {
        /* Frightened: actively pick the legal move maximizing distance from Pac-Man */
        float bestScore = -1e9f;
        for (int d = 0; d < 4; ++d) {
            if (DX[d] == forbidX && DY[d] == forbidY) continue;
            int nc = WrapCol(g->col + DX[d]);
            int nr = g->row + DY[d];
            if (!IsWalkableForGhost(nc, nr, false)) continue;
            float dist = TileDist((float)nc, (float)nr, pacman.pos.x, pacman.pos.y);
            /* Slight jitter so all 4 frightened ghosts fan out naturally */
            float s = dist + (float)GetRandomValue(0, 150) / 100.0f;
            if (s > bestScore) {
                bestScore = s;
                chosenDir = d;
            }
        }
        /* Dead-end fallback allows reversing */
        if (chosenDir < 0) {
            for (int d = 0; d < 4; ++d) {
                int nc = WrapCol(g->col + DX[d]);
                int nr = g->row + DY[d];
                if (IsWalkableForGhost(nc, nr, false)) {
                    chosenDir = d;
                    break;
                }
            }
        }
    } else {
        Vector2 target = GetGhostTargetTile(g);
        chosenDir = FindShortestStepDir(g->col, g->row, (int)target.x, (int)target.y,
                                        allowGate, forbidX, forbidY);
    }

    if (chosenDir < 0) {
        for (int d = 0; d < 4; ++d) {
            int nc = WrapCol(g->col + DX[d]);
            int nr = g->row + DY[d];
            if (IsWalkableForGhost(nc, nr, allowGate)) {
                chosenDir = d;
                break;
            }
        }
    }

    if (chosenDir >= 0) {
        g->dirX = DX[chosenDir];
        g->dirY = DY[chosenDir];
        int rawNextC = g->col + g->dirX;
        int rawNextR = g->row + g->dirY;

        if (rawNextC < 0) {
            g->crossingTunnel = true;
            g->tunnelExitDir = -1;
            g->targetCol = MAP_COLS - 1;
        } else if (rawNextC >= MAP_COLS) {
            g->crossingTunnel = true;
            g->tunnelExitDir = 1;
            g->targetCol = 0;
        } else {
            g->crossingTunnel = false;
            g->tunnelExitDir = 0;
            g->targetCol = rawNextC;
        }
        g->targetRow = rawNextR;
    } else {
        g->targetCol = g->col;
        g->targetRow = g->row;
        g->crossingTunnel = false;
    }
}

static void ReverseAllActiveGhosts(void) {
    for (int i = 0; i < MAX_GHOSTS; ++i) {
        Ghost *g = &ghosts[i];
        if (g->inHouse || g->isEaten || g->crossingTunnel) continue;
        if (g->dirX == 0 && g->dirY == 0) continue;
        int oldC = g->col;
        int oldR = g->row;
        g->col = g->targetCol;
        g->row = g->targetRow;
        g->targetCol = oldC;
        g->targetRow = oldR;
        g->dirX = -g->dirX;
        g->dirY = -g->dirY;
    }
}

/* -------------------------------------------------------------------------- */
/* Input Handling (Keyboard + Touch D-Pad + Swipe)                            */
/* -------------------------------------------------------------------------- */

static void BufferPacmanInput(void) {
    /* Keyboard */
    if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) { pacman.nextDirX = 1;  pacman.nextDirY = 0; }
    if (IsKeyDown(KEY_LEFT)  || IsKeyDown(KEY_A)) { pacman.nextDirX = -1; pacman.nextDirY = 0; }
    if (IsKeyDown(KEY_UP)    || IsKeyDown(KEY_W)) { pacman.nextDirX = 0;  pacman.nextDirY = -1; }
    if (IsKeyDown(KEY_DOWN)  || IsKeyDown(KEY_S)) { pacman.nextDirX = 0;  pacman.nextDirY = 1; }

    /* Swipe Gesture anywhere on the ENTIRE screen (silky-smooth chained turns!) */
    bool pointerDown = (GetTouchPointCount() > 0) || IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    Vector2 pointerPos = (GetTouchPointCount() > 0) ? GetTouchPosition(0) : GetMousePosition();

    bool onHudBtn = CheckCollisionPointRec(pointerPos, layout.btnMute) ||
                    CheckCollisionPointRec(pointerPos, layout.btnPause);

    if (pointerDown) {
        if (!swipeActive && !onHudBtn) {
            swipeActive = true;
            swipeStart = pointerPos;
        } else if (swipeActive) {
            float dx = pointerPos.x - swipeStart.x;
            float dy = pointerPos.y - swipeStart.y;
            float threshold = fmaxf(16.0f, fminf(layout.screenW, layout.screenH) * 0.025f);
            if (fabsf(dx) > threshold || fabsf(dy) > threshold) {
                if (fabsf(dx) >= fabsf(dy)) {
                    pacman.nextDirX = (dx > 0) ? 1 : -1;
                    pacman.nextDirY = 0;
                } else {
                    pacman.nextDirX = 0;
                    pacman.nextDirY = (dy > 0) ? 1 : -1;
                }
                swipeFeedbackPos = pointerPos;
                swipeFeedbackDirX = pacman.nextDirX;
                swipeFeedbackDirY = pacman.nextDirY;
                swipeFeedbackTimer = 0.28f;
                swipeStart = pointerPos; /* Instant chained turns without lifting finger! */
            }
        }
    } else {
        swipeActive = false;
    }
}

/* -------------------------------------------------------------------------- */
/* Gameplay Update                                                            */
/* -------------------------------------------------------------------------- */

static void AdvancePacmanTarget(void) {
    int rawC = pacman.col + pacman.dirX;
    int rawR = pacman.row + pacman.dirY;
    if (IsWalkableForPacman(rawC, rawR)) {
        if (rawC < 0) {
            pacman.crossingTunnel = true;
            pacman.tunnelExitDir = -1;
            pacman.targetCol = MAP_COLS - 1;
        } else if (rawC >= MAP_COLS) {
            pacman.crossingTunnel = true;
            pacman.tunnelExitDir = 1;
            pacman.targetCol = 0;
        } else {
            pacman.crossingTunnel = false;
            pacman.tunnelExitDir = 0;
            pacman.targetCol = rawC;
        }
        pacman.targetRow = rawR;
    } else {
        pacman.dirX = 0;
        pacman.dirY = 0;
        pacman.targetCol = pacman.col;
        pacman.targetRow = pacman.row;
        pacman.crossingTunnel = false;
    }
}

static void UpdatePacman(float dt) {
    BufferPacmanInput();

    if (pacman.dirX != 0 || pacman.dirY != 0) {
        pacman.mouthPhase += dt * (pacman.boostTimer > 0.0f ? 22.0f : 15.0f);
    }

    if (pacman.boostTimer > 0.0f) {
        pacman.boostTimer = fmaxf(0.0f, pacman.boostTimer - dt);
        pacman.speed = PACMAN_BOOST_TILES_PS;
        pacman.trailTimer -= dt;
        if (pacman.trailTimer <= 0.0f && (pacman.dirX != 0 || pacman.dirY != 0)) {
            pacman.trailTimer = 0.045f;
            SpawnParticles(pacman.pos, (Color){255, 140, 30, 255}, 1, 0.8f);
        }
    } else {
        pacman.speed = PACMAN_DEFAULT_TILES_PS;
    }

    /* Instant 180-degree reversal (safe even outside tunnel crossing) */
    if (!pacman.crossingTunnel && IsOpposite(pacman.nextDirX, pacman.nextDirY, pacman.dirX, pacman.dirY)) {
        int oldC = pacman.col;
        int oldR = pacman.row;
        pacman.col = pacman.targetCol;
        pacman.row = pacman.targetRow;
        pacman.targetCol = oldC;
        pacman.targetRow = oldR;
        pacman.dirX = pacman.nextDirX;
        pacman.dirY = pacman.nextDirY;
    }

    /* Starting from standstill */
    if (pacman.dirX == 0 && pacman.dirY == 0) {
        if ((pacman.nextDirX != 0 || pacman.nextDirY != 0) &&
            IsWalkableForPacman(pacman.col + pacman.nextDirX, pacman.row + pacman.nextDirY)) {
            pacman.dirX = pacman.nextDirX;
            pacman.dirY = pacman.nextDirY;
            AdvancePacmanTarget();
        }
    } else {
        /* Cornering assist: if perpendicular turn is buffered and we're close to target tile center */
        if (!pacman.crossingTunnel &&
            (pacman.nextDirX != 0 || pacman.nextDirY != 0) &&
            (pacman.nextDirX != pacman.dirX || pacman.nextDirY != pacman.dirY) &&
            !IsOpposite(pacman.nextDirX, pacman.nextDirY, pacman.dirX, pacman.dirY)) {
            float distToCur = TileDist(pacman.pos.x, pacman.pos.y, (float)pacman.col, (float)pacman.row);
            if (distToCur < 0.24f && IsWalkableForPacman(pacman.col + pacman.nextDirX, pacman.row + pacman.nextDirY)) {
                /* Snap gently backward to execute super-crisp corner turn */
                pacman.pos.x = (float)pacman.col;
                pacman.pos.y = (float)pacman.row;
                pacman.dirX = pacman.nextDirX;
                pacman.dirY = pacman.nextDirY;
                AdvancePacmanTarget();
            }
        }

        float step = pacman.speed * dt;

        if (pacman.crossingTunnel) {
            /* Smoothly glide off one edge and reappear on the opposite edge (NO cross-screen teleport!) */
            pacman.pos.x += (float)pacman.tunnelExitDir * step;
            pacman.pos.y = (float)pacman.targetRow;
            if (pacman.tunnelExitDir < 0 && pacman.pos.x < -0.5f) {
                pacman.pos.x += (float)MAP_COLS;
                pacman.col = MAP_COLS - 1;
                pacman.row = pacman.targetRow;
                pacman.crossingTunnel = false;
                AdvancePacmanTarget();
            } else if (pacman.tunnelExitDir > 0 && pacman.pos.x > (float)MAP_COLS - 0.5f) {
                pacman.pos.x -= (float)MAP_COLS;
                pacman.col = 0;
                pacman.row = pacman.targetRow;
                pacman.crossingTunnel = false;
                AdvancePacmanTarget();
            }
        } else {
            float tx = (float)pacman.targetCol;
            float ty = (float)pacman.targetRow;
            float dist = TileDist(pacman.pos.x, pacman.pos.y, tx, ty);

            if (dist <= step) {
                pacman.pos.x = tx;
                pacman.pos.y = ty;
                pacman.col = pacman.targetCol;
                pacman.row = pacman.targetRow;

                if ((pacman.nextDirX != 0 || pacman.nextDirY != 0) &&
                    IsWalkableForPacman(pacman.col + pacman.nextDirX, pacman.row + pacman.nextDirY)) {
                    pacman.dirX = pacman.nextDirX;
                    pacman.dirY = pacman.nextDirY;
                }
                AdvancePacmanTarget();
            } else if (dist > 0.0001f) {
                pacman.pos.x += ((tx - pacman.pos.x) / dist) * step;
                pacman.pos.y += ((ty - pacman.pos.y) / dist) * step;
            }
        }
    }

    if (pacman.dirX > 0) pacman.rotation = 0.0f;
    else if (pacman.dirX < 0) pacman.rotation = 180.0f;
    else if (pacman.dirY > 0) pacman.rotation = 90.0f;
    else if (pacman.dirY < 0) pacman.rotation = 270.0f;
}

static void CollectPellets(void) {
    int c = (int)floorf(pacman.pos.x + 0.5f);
    int r = (int)floorf(pacman.pos.y + 0.5f);
    if (!IsInsideMap(c, r)) return;

    char tile = activeMap[r][c];
    if (tile == '.') {
        activeMap[r][c] = ' ';
        score += PELLET_SCORE;
        pelletsRemaining--;
        if (score > highScore) highScore = score;
        SpawnParticles((Vector2){(float)c, (float)r}, MAZE_THEMES[currentLevel].pellet, 4, 1.8f);
        PlaySfx(chompToggle ? sfxChompA : sfxChompB);
        chompToggle = !chompToggle;
    } else if (tile == 'o') {
        activeMap[r][c] = ' ';
        score += POWER_BERRY_SCORE;
        pelletsRemaining--;
        if (score > highScore) highScore = score;

        frightenedTimer = FRIGHTENED_DURATION;
        ghostComboScore = GHOST_SCORE_START;
        for (int i = 0; i < MAX_GHOSTS; ++i) {
            if (!ghosts[i].isEaten) ghosts[i].isFrightened = true;
        }
        ReverseAllActiveGhosts();

        hitstopTimer = 0.045f;
        screenShake = fmaxf(screenShake, 0.16f);
        AddFloatingText((Vector2){(float)c, (float)r}, "GHOST HUNT!", SKYBLUE);
        SpawnParticles((Vector2){(float)c, (float)r}, SKYBLUE, 22, 4.5f);
        PlaySfx(sfxPower);
    }
}

static void TriggerPlayerHit(void) {
    screenShake = 0.45f;
    hitstopTimer = HITSTOP_DURATION;
    SpawnParticles(pacman.pos, (Color){255, 220, 60, 255}, 34, 5.2f);
    PlaySfx(sfxDeath);
    pacman.lives--;
    stateTimer = DYING_DURATION;
    currentState = STATE_DYING;
}

static void UpdateBonusItems(float dt) {
    for (int i = 0; i < MAX_BONUS_ITEMS; ++i) {
        PowerItem *item = &bonusItems[i];
        if (!item->active) {
            item->timer -= dt;
            if (item->timer <= 0.0f) {
                Vector2 pos = FindSafeBonusTile();
                item->col = (int)pos.x;
                item->row = (int)pos.y;
                item->active = true;
                item->timer = BONUS_LIFETIME;
                SpawnParticles(pos, WHITE, 8, 2.2f);
            }
            continue;
        }

        item->timer -= dt;
        if (item->timer <= 0.0f) {
            item->active = false;
            item->timer = BONUS_RESPAWN_TIME;
            continue;
        }

        if (TileDist(pacman.pos.x, pacman.pos.y, (float)item->col, (float)item->row) > 0.68f) {
            continue;
        }

        Vector2 hitPos = {(float)item->col, (float)item->row};
        item->active = false;
        item->timer = BONUS_RESPAWN_TIME;

        switch (item->type) {
            case ITEM_PEPPER:
                pacman.boostTimer = PACMAN_BOOST_DURATION;
                score += 100;
                AddFloatingText(hitPos, "TURBO! +100", ORANGE);
                SpawnParticles(hitPos, ORANGE, 24, 4.5f);
                PlaySfx(sfxBonus);
                break;

            case ITEM_APPLE:
                if (pacman.lives < 3) {
                    pacman.lives++;
                    AddFloatingText(hitPos, "1UP! +LIFE", (Color){80, 255, 130, 255});
                    score += 100;
                } else {
                    AddFloatingText(hitPos, "+250 MAX HP", (Color){80, 255, 130, 255});
                    score += 250;
                }
                SpawnParticles(hitPos, (Color){80, 255, 130, 255}, 24, 4.5f);
                PlaySfx(sfxExtraLife);
                break;

            case ITEM_MUSHROOM:
                AddFloatingText(hitPos, "POISON!", (Color){220, 90, 255, 255});
                SpawnParticles(hitPos, PURPLE, 28, 4.8f);
                PlaySfx(sfxHazard);
                TriggerPlayerHit();
                return;

            case ITEM_BERRY:
                score += 300;
                AddFloatingText(hitPos, "+300 CHERRY", GOLD);
                SpawnParticles(hitPos, GOLD, 22, 4.2f);
                PlaySfx(sfxBonus);
                break;
        }
        if (score > highScore) highScore = score;
    }
}

static void UpdateScatterCycle(float dt) {
    if (frightenedTimer > 0.0f) return; /* Pause scatter/chase timer while frightened */
    if (scatterPhase >= 7) {
        isScatterMode = false;
        return;
    }
    scatterTimer -= dt;
    if (scatterTimer <= 0.0f) {
        scatterPhase++;
        isScatterMode = (scatterPhase % 2 == 0);
        if (scatterPhase == 1) scatterTimer = 20.0f;
        else if (scatterPhase == 2) scatterTimer = 7.0f;
        else if (scatterPhase == 3) scatterTimer = 20.0f;
        else if (scatterPhase == 4) scatterTimer = 5.0f;
        else if (scatterPhase == 5) scatterTimer = 20.0f;
        else if (scatterPhase == 6) scatterTimer = 5.0f;
        else { isScatterMode = false; scatterTimer = 9999.0f; }
        ReverseAllActiveGhosts();
    }
}

static void UpdateGhosts(float dt) {
    float pelletRatio = (totalPellets > 0) ? ((float)pelletsRemaining / (float)totalPellets) : 1.0f;

    for (int i = 0; i < MAX_GHOSTS; ++i) {
        Ghost *g = &ghosts[i];

        /* Staggered release from ghost house */
        if (g->inHouse && g->releaseTimer > 0.0f) {
            g->releaseTimer -= dt;
            /* Gentle bob inside the ghost house */
            g->pos.y = (float)g->spawnRow + sinf((float)GetTime() * 5.0f + i) * 0.14f;
            continue;
        }

        float spd = g->baseSpeed;
        /* Blinky Cruise Elroy boost when pellets run low! */
        if (g->type == GHOST_BLINKY && !g->isFrightened && !g->isEaten) {
            if (pelletRatio <= 0.12f) spd *= 1.24f;
            else if (pelletRatio <= 0.25f) spd *= 1.12f;
        }
        if (g->isEaten) spd *= GHOST_EATEN_MULT;
        else if (g->isFrightened) spd *= GHOST_FRIGHT_MULT;

        float step = spd * dt;

        if (g->crossingTunnel) {
            g->pos.x += (float)g->tunnelExitDir * step;
            g->pos.y = (float)g->targetRow;
            if (g->tunnelExitDir < 0 && g->pos.x < -0.5f) {
                g->pos.x += (float)MAP_COLS;
                g->col = MAP_COLS - 1;
                g->row = g->targetRow;
                g->crossingTunnel = false;
                ChooseGhostNextMove(g);
            } else if (g->tunnelExitDir > 0 && g->pos.x > (float)MAP_COLS - 0.5f) {
                g->pos.x -= (float)MAP_COLS;
                g->col = 0;
                g->row = g->targetRow;
                g->crossingTunnel = false;
                ChooseGhostNextMove(g);
            }
        } else {
            float tx = (float)g->targetCol;
            float ty = (float)g->targetRow;
            float dist = TileDist(g->pos.x, g->pos.y, tx, ty);

            if (dist <= step) {
                g->pos.x = tx;
                g->pos.y = ty;
                g->col = g->targetCol;
                g->row = g->targetRow;

                if (g->inHouse && g->col == ghostGateCol && g->row == ghostGateRow - 1) {
                    g->inHouse = false;
                }
                if (g->isEaten && g->col == ghostHouseHomeCol && g->row == ghostHouseHomeRow) {
                    g->isEaten = false;
                    g->isFrightened = false;
                    g->inHouse = true;
                    g->releaseTimer = 0.6f;
                }
                ChooseGhostNextMove(g);
            } else if (dist > 0.0001f) {
                g->pos.x += ((tx - g->pos.x) / dist) * step;
                g->pos.y += ((ty - g->pos.y) / dist) * step;
            }
        }

        /* Ghost collision with Pac-Man */
        if (g->isEaten) continue;
        if (TileDist(pacman.pos.x, pacman.pos.y, g->pos.x, g->pos.y) < 0.68f) {
            if (g->isFrightened) {
                g->isEaten = true;
                g->isFrightened = false;
                ghostsEatenTotal++;
                score += ghostComboScore;
                if (score > highScore) highScore = score;
                AddFloatingText(g->pos, TextFormat("+%d", ghostComboScore), SKYBLUE);
                SpawnParticles(g->pos, SKYBLUE, 26, 4.8f);
                ghostComboScore = (ghostComboScore < 1600) ? ghostComboScore * 2 : 1600;
                hitstopTimer = HITSTOP_DURATION;
                screenShake = fmaxf(screenShake, 0.14f);
                PlaySfx(sfxEatGhost);
            } else {
                TriggerPlayerHit();
                return;
            }
        }
    }
}

static void UpdateGameplay(float dt) {
    if (screenShake > 0.0f) screenShake = fmaxf(0.0f, screenShake - dt * 1.4f);

    if (hitstopTimer > 0.0f) {
        hitstopTimer = fmaxf(0.0f, hitstopTimer - dt);
        UpdateParticles(dt * 0.3f);
        return;
    }

    if (frightenedTimer > 0.0f) {
        frightenedTimer = fmaxf(0.0f, frightenedTimer - dt);
        if (frightenedTimer <= 0.0f) {
            for (int i = 0; i < MAX_GHOSTS; ++i) ghosts[i].isFrightened = false;
            ghostComboScore = GHOST_SCORE_START;
        }
    } else {
        UpdateScatterCycle(dt);
    }

    UpdatePacman(dt);
    CollectPellets();

    if (pelletsRemaining <= 0) {
        int bonus = LEVEL_CLEAR_BASE_SCORE * stageNumber;
        score += bonus;
        if (score > highScore) highScore = score;
        AddFloatingText(pacman.pos, TextFormat("CLEAR! +%d", bonus), GOLD);
        SpawnParticles(pacman.pos, GOLD, 55, 6.0f);
        PlaySfx(sfxClear);
        stateTimer = LEVEL_CLEAR_DURATION;
        currentState = STATE_LEVEL_CLEAR;
        return;
    }

    UpdateGhosts(dt);
    if (currentState != STATE_PLAYING) {
        UpdateParticles(dt);
        return;
    }

    UpdateBonusItems(dt);
    UpdateParticles(dt);
}

/* -------------------------------------------------------------------------- */
/* Rendering — Crisp Connected Neon Arcade Graphics                           */
/* -------------------------------------------------------------------------- */

static void DrawStarfield(void) {
    float t = (float)GetTime();
    for (int i = 0; i < MAX_STARS; ++i) {
        float x = stars[i].x * layout.screenW;
        float y = fmodf(stars[i].y + stars[i].speed * t * 0.25f, 1.0f) * layout.screenH;
        float a = 0.20f + 0.35f * (0.5f + 0.5f * sinf(t * 2.2f + stars[i].phase));
        DrawCircleV((Vector2){x, y}, stars[i].size, Fade((Color){180, 210, 255, 255}, a));
    }
}

static void DrawMaze(bool flashWhite) {
    const MazeTheme *th = &MAZE_THEMES[currentLevel];
    float ts = layout.tileSize;
    float timeNow = (float)GetTime();

    Color edgeCol = flashWhite ? WHITE : th->wallEdge;
    Color fillCol = flashWhite ? (Color){40, 60, 120, 255} : th->wallFill;
    Color glowCol = flashWhite ? Fade(WHITE, 0.35f) : th->wallGlow;

    /* Maze dark backdrop */
    DrawRectangleRounded(
        (Rectangle){layout.mazeX - 4, layout.mazeY - 4, layout.mazeW + 8, layout.mazeH + 8},
        0.02f, 6, th->floor);

    /* Subtle grid lines */
    Color gridCol = Fade(edgeCol, 0.06f);
    for (int r = 1; r < MAP_ROWS; ++r) {
        float y = layout.mazeY + r * ts;
        DrawLineV((Vector2){layout.mazeX, y}, (Vector2){layout.mazeX + layout.mazeW, y}, gridCol);
    }
    for (int c = 1; c < MAP_COLS; ++c) {
        float x = layout.mazeX + c * ts;
        DrawLineV((Vector2){x, layout.mazeY}, (Vector2){x, layout.mazeY + layout.mazeH}, gridCol);
    }

    float thick = fmaxf(2.0f, ts * 0.095f);

    for (int r = 0; r < MAP_ROWS; ++r) {
        for (int c = 0; c < MAP_COLS; ++c) {
            float x = layout.mazeX + c * ts;
            float y = layout.mazeY + r * ts;
            char tile = activeMap[r][c];

            if (tile == '#') {
                bool wN = (r > 0) && activeMap[r - 1][c] == '#';
                bool wS = (r < MAP_ROWS - 1) && activeMap[r + 1][c] == '#';
                bool wW = (c > 0) && activeMap[r][c - 1] == '#';
                bool wE = (c < MAP_COLS - 1) && activeMap[r][c + 1] == '#';

                float pad = ts * 0.08f;
                float rx = x + (wW ? 0 : pad);
                float ry = y + (wN ? 0 : pad);
                float rw = ts - (wW ? 0 : pad) - (wE ? 0 : pad);
                float rh = ts - (wN ? 0 : pad) - (wS ? 0 : pad);

                DrawRectangleRec((Rectangle){rx, ry, rw, rh}, fillCol);

                /* Neon outer borders only where wall meets open space! */
                if (!wN) {
                    DrawLineEx((Vector2){rx, ry}, (Vector2){rx + rw, ry}, thick * 1.9f, glowCol);
                    DrawLineEx((Vector2){rx, ry}, (Vector2){rx + rw, ry}, thick, edgeCol);
                }
                if (!wS) {
                    DrawLineEx((Vector2){rx, ry + rh}, (Vector2){rx + rw, ry + rh}, thick * 1.9f, glowCol);
                    DrawLineEx((Vector2){rx, ry + rh}, (Vector2){rx + rw, ry + rh}, thick, edgeCol);
                }
                if (!wW) {
                    DrawLineEx((Vector2){rx, ry}, (Vector2){rx, ry + rh}, thick * 1.9f, glowCol);
                    DrawLineEx((Vector2){rx, ry}, (Vector2){rx, ry + rh}, thick, edgeCol);
                }
                if (!wE) {
                    DrawLineEx((Vector2){rx + rw, ry}, (Vector2){rx + rw, ry + rh}, thick * 1.9f, glowCol);
                    DrawLineEx((Vector2){rx + rw, ry}, (Vector2){rx + rw, ry + rh}, thick, edgeCol);
                }
            } else if (tile == '=') {
                /* Glowing pink ghost house energy gate */
                float gy = y + ts * 0.5f;
                DrawLineEx((Vector2){x, gy}, (Vector2){x + ts, gy}, fmaxf(4.0f, ts * 0.22f), Fade(PINK, 0.35f));
                DrawLineEx((Vector2){x, gy}, (Vector2){x + ts, gy}, fmaxf(2.0f, ts * 0.10f), (Color){255, 165, 225, 255});
            } else if (tile == '.') {
                Vector2 center = {x + ts * 0.5f, y + ts * 0.5f};
                float rDot = fmaxf(2.2f, ts * 0.105f);
                DrawCircleV(center, rDot * 1.9f, Fade(th->pellet, 0.16f));
                DrawCircleV(center, rDot, th->pellet);
            } else if (tile == 'o') {
                Vector2 center = {x + ts * 0.5f, y + ts * 0.5f};
                float pulse = 0.90f + 0.16f * sinf(timeNow * 6.5f);
                float rPow = fmaxf(7.0f, ts * 0.34f) * pulse;
                DrawCircleV(center, rPow * 1.45f, Fade(SKYBLUE, 0.24f));
                if (texPower.id != 0) {
                    Rectangle src = {0, 0, (float)texPower.width, (float)texPower.height};
                    Rectangle dst = {center.x, center.y, rPow * 2.25f, rPow * 2.25f};
                    DrawTexturePro(texPower, src, dst, (Vector2){rPow * 1.125f, rPow * 1.125f},
                                   timeNow * 28.0f, WHITE);
                } else {
                    DrawCircleV(center, rPow * 0.85f, th->power);
                    DrawCircleV((Vector2){center.x - rPow * 0.22f, center.y - rPow * 0.22f}, rPow * 0.28f, WHITE);
                }
            }
        }
    }

    /* Subtle tunnel indicator arrows at left/right openings */
    float arrowAlpha = 0.35f + 0.25f * sinf(timeNow * 4.0f);
    for (int r = 0; r < MAP_ROWS; ++r) {
        if (activeMap[r][0] != '#' && activeMap[r][MAP_COLS - 1] != '#') {
            Vector2 lPos = {layout.mazeX + ts * 0.22f, layout.mazeY + (r + 0.5f) * ts};
            Vector2 rPos = {layout.mazeX + layout.mazeW - ts * 0.22f, layout.mazeY + (r + 0.5f) * ts};
            float aSz = ts * 0.16f;
            DrawTriangle(
                (Vector2){lPos.x - aSz, lPos.y},
                (Vector2){lPos.x + aSz * 0.5f, lPos.y + aSz * 0.7f},
                (Vector2){lPos.x + aSz * 0.5f, lPos.y - aSz * 0.7f},
                Fade(th->wallEdge, arrowAlpha));
            DrawTriangle(
                (Vector2){rPos.x + aSz, rPos.y},
                (Vector2){rPos.x - aSz * 0.5f, rPos.y - aSz * 0.7f},
                (Vector2){rPos.x - aSz * 0.5f, rPos.y + aSz * 0.7f},
                Fade(th->wallEdge, arrowAlpha));
        }
    }
}

static void DrawBonusItem(const PowerItem *item) {
    if (!item->active) return;

    /* Blink smoothly during last 3 seconds */
    if (item->timer < 3.0f && ((int)(item->timer * 8.0f) % 2 == 0)) return;

    float ts = layout.tileSize;
    Vector2 center = GridToScreen(item->col, item->row);
    float bob = sinf((float)GetTime() * 5.0f + item->type * 1.3f) * (ts * 0.06f);
    center.y += bob;
    float radius = ts * 0.36f;

    Texture2D tex = {0};
    Color glow = WHITE;
    switch (item->type) {
        case ITEM_PEPPER:   tex = texPepper;   glow = ORANGE; break;
        case ITEM_APPLE:    tex = texApple;    glow = (Color){80, 255, 130, 255}; break;
        case ITEM_MUSHROOM: tex = texMushroom; glow = (Color){220, 70, 255, 255}; break;
        case ITEM_BERRY:    tex = texBerry;    glow = (Color){255, 90, 110, 255}; break;
    }

    /* Soft halo */
    DrawCircleV(center, radius * 1.45f, Fade(glow, 0.22f));
    if (item->type == ITEM_MUSHROOM) {
        /* Distinct warning ring for poison hazard! */
        float ring = radius * (1.2f + 0.18f * sinf((float)GetTime() * 10.0f));
        DrawCircleLines((int)center.x, (int)center.y, ring, Fade(RED, 0.85f));
    }

    if (tex.id != 0) {
        Rectangle src = {0, 0, (float)tex.width, (float)tex.height};
        Rectangle dst = {center.x, center.y, radius * 2.15f, radius * 2.15f};
        DrawTexturePro(tex, src, dst, (Vector2){radius * 1.075f, radius * 1.075f}, 0.0f, WHITE);
    } else {
        DrawCircleV(center, radius * 0.9f, glow);
        if (item->type == ITEM_MUSHROOM) {
            DrawTextFitted("!", (int)center.x, (int)(center.y - radius * 0.55f), (int)(radius * 1.2f), (int)ts, WHITE);
        }
    }
}

static void DrawGhostSprite(Vector2 center, float radius, Color bodyColor, int dirX, int dirY,
                            bool frightened, bool flashWhite, bool eaten, float timeNow) {
    if (!eaten) {
        Color col = frightened ? (flashWhite ? WHITE : (Color){40, 88, 255, 255}) : bodyColor;

        /* Soft neon aura */
        DrawCircleV(center, radius * 1.28f, Fade(col, 0.18f));

        /* Rounded dome head */
        DrawCircleSector(center, radius, 180.0f, 360.0f, 20, col);
        DrawRectangleRec((Rectangle){center.x - radius, center.y - 1.0f, radius * 2.0f, radius * 0.72f}, col);

        /* Animated waving 3-lobe skirt */
        float wave = sinf(timeNow * 14.0f) * (radius * 0.12f);
        float skirtY = center.y + radius * 0.65f;
        float lobeR = radius / 3.0f;
        for (int k = 0; k < 3; ++k) {
            float lx = center.x - radius + lobeR * (1.0f + k * 2.0f);
            float ly = skirtY + ((k % 2 == 0) ? wave : -wave);
            DrawCircleV((Vector2){lx, ly}, lobeR * 1.05f, col);
        }

        /* Gloss highlight */
        DrawCircleV((Vector2){center.x - radius * 0.42f, center.y - radius * 0.42f},
                    radius * 0.22f, Fade(WHITE, 0.24f));
    }

    /* Eyes */
    float eyeOffX = radius * 0.36f;
    float eyeOffY = -radius * 0.14f;
    float eyeR = radius * 0.28f;
    float pupilR = radius * 0.15f;

    if (frightened && !eaten) {
        Color faceCol = flashWhite ? RED : (Color){255, 225, 200, 255};
        DrawCircleV((Vector2){center.x - eyeOffX, center.y + eyeOffY}, radius * 0.14f, faceCol);
        DrawCircleV((Vector2){center.x + eyeOffX, center.y + eyeOffY}, radius * 0.14f, faceCol);
        /* Wavy scared mouth */
        float my = center.y + radius * 0.30f;
        float stepX = radius * 0.26f;
        for (int s = -2; s < 2; ++s) {
            float x1 = center.x + s * stepX;
            float y1 = my + ((s & 1) ? -radius * 0.10f : radius * 0.10f);
            float x2 = center.x + (s + 1) * stepX;
            float y2 = my + (((s + 1) & 1) ? -radius * 0.10f : radius * 0.10f);
            DrawLineEx((Vector2){x1, y1}, (Vector2){x2, y2}, fmaxf(1.5f, radius * 0.12f), faceCol);
        }
    } else {
        Vector2 look = {(float)dirX * radius * 0.12f, (float)dirY * radius * 0.12f};
        DrawCircleV((Vector2){center.x - eyeOffX, center.y + eyeOffY}, eyeR, WHITE);
        DrawCircleV((Vector2){center.x + eyeOffX, center.y + eyeOffY}, eyeR, WHITE);
        DrawCircleV((Vector2){center.x - eyeOffX + look.x, center.y + eyeOffY + look.y}, pupilR, (Color){18, 45, 165, 255});
        DrawCircleV((Vector2){center.x + eyeOffX + look.x, center.y + eyeOffY + look.y}, pupilR, (Color){18, 45, 165, 255});
    }
}

static void DrawPacmanSprite(Vector2 center, float radius, float rotationDeg, float mouthDeg, bool boosted) {
    /* Outer glow */
    Color glow = boosted ? ORANGE : YELLOW;
    DrawCircleV(center, radius * 1.32f, Fade(glow, boosted ? 0.32f : 0.16f));

    if (mouthDeg < 2.0f) {
        DrawCircleV(center, radius, (Color){255, 224, 38, 255});
    } else {
        float startA = rotationDeg + mouthDeg * 0.5f;
        float endA = rotationDeg + 360.0f - mouthDeg * 0.5f;
        DrawCircleSector(center, radius, startA, endA, 28, (Color){255, 224, 38, 255});
    }

    /* Subtle eye placed relative to heading */
    float rad = rotationDeg * DEG2RAD;
    float perp = rad - PI * 0.5f;
    if (cosf(rad) < -0.5f) perp = rad + PI * 0.5f; /* Keep eye on top when moving left */
    Vector2 eyePos = {
        center.x + cosf(rad) * radius * 0.20f + cosf(perp) * radius * 0.44f,
        center.y + sinf(rad) * radius * 0.20f + sinf(perp) * radius * 0.44f
    };
    DrawCircleV(eyePos, fmaxf(2.0f, radius * 0.16f), (Color){20, 20, 30, 255});
}

static void DrawProceduralHeart(float x, float y, float size, bool filled) {
    if (texHeart.id != 0) {
        float drawSz = size * 1.24f;
        Rectangle src = {0, 0, (float)texHeart.width, (float)texHeart.height};
        Rectangle dst = {x, y, drawSz, drawSz};
        Color tint = filled ? WHITE : Fade((Color){120, 130, 165, 255}, 0.32f);
        DrawTexturePro(texHeart, src, dst, (Vector2){drawSz * 0.5f, drawSz * 0.5f}, 0.0f, tint);
        return;
    }
    /* Fallback procedural heart with correct CCW triangle winding! */
    Color c = filled ? (Color){255, 65, 85, 255} : (Color){65, 70, 95, 255};
    float r = size * 0.27f;
    DrawCircleV((Vector2){x - r, y - r * 0.35f}, r, c);
    DrawCircleV((Vector2){x + r, y - r * 0.35f}, r, c);
    DrawTriangle(
        (Vector2){x - size * 0.52f, y - r * 0.15f},
        (Vector2){x, y + size * 0.50f},
        (Vector2){x + size * 0.52f, y - r * 0.15f},
        c);
}

static void DrawSpeakerIcon(Rectangle btn, bool muted) {
    float cx = btn.x + btn.width * 0.5f;
    float cy = btn.y + btn.height * 0.5f;
    float s = btn.height * 0.24f;
    Color col = muted ? (Color){255, 95, 110, 255} : (Color){90, 215, 255, 255};

    /* Speaker box */
    DrawRectangleRec((Rectangle){cx - s * 1.15f, cy - s * 0.48f, s * 0.65f, s * 0.96f}, col);
    /* Speaker cone (CCW triangle!) */
    DrawTriangle(
        (Vector2){cx - s * 0.60f, cy - s * 0.45f},
        (Vector2){cx - s * 0.60f, cy + s * 0.45f},
        (Vector2){cx + s * 0.30f, cy + s * 1.05f},
        col);
    DrawTriangle(
        (Vector2){cx - s * 0.60f, cy - s * 0.45f},
        (Vector2){cx + s * 0.30f, cy + s * 1.05f},
        (Vector2){cx + s * 0.30f, cy - s * 1.05f},
        col);

    if (muted) {
        float th = fmaxf(2.0f, s * 0.28f);
        DrawLineEx((Vector2){cx + s * 0.55f, cy - s * 0.55f}, (Vector2){cx + s * 1.35f, cy + s * 0.55f}, th, col);
        DrawLineEx((Vector2){cx + s * 1.35f, cy - s * 0.55f}, (Vector2){cx + s * 0.55f, cy + s * 0.55f}, th, col);
    } else {
        float th = fmaxf(1.8f, s * 0.20f);
        DrawRing((Vector2){cx + s * 0.30f, cy}, s * 0.42f, s * 0.42f + th, -45.0f, 45.0f, 12, col);
        DrawRing((Vector2){cx + s * 0.30f, cy}, s * 0.85f, s * 0.85f + th, -50.0f, 50.0f, 12, col);
    }
}

static void DrawPauseIcon(Rectangle btn) {
    float cx = btn.x + btn.width * 0.5f;
    float cy = btn.y + btn.height * 0.5f;
    float bw = fmaxf(3.5f, btn.width * 0.14f);
    float bh = btn.height * 0.44f;
    float gap = btn.width * 0.10f;
    Color col = (Color){255, 220, 70, 255};
    DrawRectangleRounded((Rectangle){cx - gap * 0.5f - bw, cy - bh * 0.5f, bw, bh}, 0.4f, 4, col);
    DrawRectangleRounded((Rectangle){cx + gap * 0.5f,      cy - bh * 0.5f, bw, bh}, 0.4f, 4, col);
}

static void DrawItemLegend(void) {
    float barY = layout.mazeY + layout.mazeH + 8.0f;
    float barW = fminf(layout.safeW, layout.mazeW + 4.0f);
    float barX = layout.safeX + (layout.safeW - barW) * 0.5f;

    struct {
        Texture2D tex;
        const char *label;
        Color color;
    } items[5] = {
        {texPower,    "HUNT",   SKYBLUE},
        {texApple,    "+1HP",   (Color){95, 255, 130, 255}},
        {texPepper,   "SPEED",  ORANGE},
        {texBerry,    "+300",   GOLD},
        {texMushroom, "POISON", (Color){225, 120, 255, 255}}
    };

    if (layout.portrait) {
        /* Crisp, super-readable 2-row Legend card for portrait phones! */
        float barH = Clamp(layout.safeH * 0.075f, 54.0f, 112.0f);
        if (barY + barH > layout.safeY + layout.safeH - 4.0f) return;

        DrawRectangleRounded((Rectangle){barX, barY, barW, barH}, 0.18f, 6, Fade((Color){12, 16, 36, 255}, 0.90f));
        DrawRectangleRoundedLinesEx((Rectangle){barX, barY, barW, barH}, 0.18f, 6, 1.5f,
                                    Fade(MAZE_THEMES[currentLevel].wallEdge, 0.42f));

        float rowH = barH * 0.5f;
        float iconSz = Clamp(rowH * 0.72f, 20.0f, 42.0f);
        int fontSize = ((int)Clamp(rowH * 0.42f, 12, 24) / 2) * 2;
        if (fontSize < 12) fontSize = 12;

        for (int i = 0; i < 5; ++i) {
            int row = (i < 3) ? 0 : 1;
            int cols = (row == 0) ? 3 : 2;
            int idx = (row == 0) ? i : (i - 3);
            float segW = barW / (float)cols;
            float sx = barX + idx * segW;
            float ry = barY + row * rowH;

            int tw = MeasureText(items[i].label, fontSize);
            float groupW = iconSz + 8.0f + (float)tw;
            float startX = sx + (segW - groupW) * 0.5f;
            if (startX < sx + 6.0f) startX = sx + 6.0f;

            if (items[i].tex.id != 0) {
                Rectangle src = {0, 0, (float)items[i].tex.width, (float)items[i].tex.height};
                Rectangle dst = {startX + iconSz * 0.5f, ry + rowH * 0.5f, iconSz, iconSz};
                DrawTexturePro(items[i].tex, src, dst, (Vector2){iconSz * 0.5f, iconSz * 0.5f}, 0.0f, WHITE);
            }
            DrawTextLeftFitted(items[i].label,
                               (int)(startX + iconSz + 8.0f),
                               (int)(ry + (rowH - fontSize) * 0.5f),
                               fontSize,
                               (int)fmaxf(30.0f, segW - iconSz - 12.0f),
                               items[i].color);
        }
        return;
    }

    /* Landscape / Desktop compact single-row legend bar */
    float barH = Clamp(layout.safeH * 0.056f, 28.0f, 40.0f);
    if (barY + barH > layout.safeY + layout.safeH - 2.0f) return;

    DrawRectangleRounded((Rectangle){barX, barY, barW, barH}, 0.28f, 6, Fade((Color){12, 16, 36, 255}, 0.90f));
    DrawRectangleRoundedLinesEx((Rectangle){barX, barY, barW, barH}, 0.28f, 6, 1.2f,
                                Fade(MAZE_THEMES[currentLevel].wallEdge, 0.38f));

    float segW = barW / 5.0f;
    float iconSz = Clamp(barH * 0.72f, 18.0f, 28.0f);
    int fontSize = (int)Clamp(barH * 0.44f, 12, 16);

    for (int i = 0; i < 5; ++i) {
        float sx = barX + i * segW;
        int tw = MeasureText(items[i].label, fontSize);
        float groupW = iconSz + 5.0f + (float)tw;
        float startX = sx + (segW - groupW) * 0.5f;
        if (startX < sx + 3.0f) startX = sx + 3.0f;

        if (items[i].tex.id != 0) {
            Rectangle src = {0, 0, (float)items[i].tex.width, (float)items[i].tex.height};
            Rectangle dst = {startX + iconSz * 0.5f, barY + barH * 0.5f, iconSz, iconSz};
            DrawTexturePro(items[i].tex, src, dst, (Vector2){iconSz * 0.5f, iconSz * 0.5f}, 0.0f, WHITE);
        }
        DrawTextLeftFitted(items[i].label,
                           (int)(startX + iconSz + 5.0f),
                           (int)(barY + (barH - fontSize) * 0.5f),
                           fontSize,
                           (int)fmaxf(24.0f, segW - iconSz - 8.0f),
                           items[i].color);
    }
}

static void DrawTouchDPad(void) {
    /* Subtle full-screen swipe hint & ghost-direction feedback (NO clunky D-Pad!) */
#if defined(PLATFORM_ANDROID)
    if (layout.portrait) {
        float legendEnd = layout.mazeY + layout.mazeH + 8.0f + Clamp(layout.safeH * 0.075f, 54.0f, 112.0f);
        float spaceBelow = (layout.safeY + layout.safeH) - legendEnd;
        if (spaceBelow > 60.0f) {
            float cy = legendEnd + spaceBelow * 0.48f;
            float cx = layout.safeX + layout.safeW * 0.5f;
            float r = Clamp(spaceBelow * 0.16f, 24.0f, 64.0f);
            float alpha = 0.22f + 0.08f * sinf((float)GetTime() * 2.4f);
            Color c = Fade(MAZE_THEMES[currentLevel].wallEdge, alpha);

            /* Minimal sleek swipe compass emblem (shows it's touch-swipe anywhere!) */
            DrawCircleLines((int)cx, (int)cy, r, Fade(c, 0.55f));
            float a = r * 0.24f;
            float d = r * 1.18f;
            DrawTriangle((Vector2){cx, cy - d - a}, (Vector2){cx - a * 0.8f, cy - d + a * 0.5f}, (Vector2){cx + a * 0.8f, cy - d + a * 0.5f}, c);
            DrawTriangle((Vector2){cx, cy + d + a}, (Vector2){cx + a * 0.8f, cy + d - a * 0.5f}, (Vector2){cx - a * 0.8f, cy + d - a * 0.5f}, c);
            DrawTriangle((Vector2){cx - d - a, cy}, (Vector2){cx - d + a * 0.5f, cy + a * 0.8f}, (Vector2){cx - d + a * 0.5f, cy - a * 0.8f}, c);
            DrawTriangle((Vector2){cx + d + a, cy}, (Vector2){cx + d - a * 0.5f, cy - a * 0.8f}, (Vector2){cx + d - a * 0.5f, cy + a * 0.8f}, c);

            int fsz = ((int)Clamp(layout.safeW * 0.028f, 12, 22) / 2) * 2;
            DrawTextFitted("SWIPE ANYWHERE TO MOVE", (int)cx, (int)(cy + d + a + 16), fsz, (int)(layout.safeW - 32), Fade(LIGHTGRAY, 0.42f));
        }
    }
#endif

    /* Brief glowing arrow feedback right where you swiped */
    if (swipeFeedbackTimer > 0.0f) {
        float t = Clamp(swipeFeedbackTimer / 0.28f, 0.0f, 1.0f);
        float sz = Clamp(layout.tileSize * 0.52f, 18.0f, 34.0f) * (1.25f - 0.25f * t);
        Vector2 p = swipeFeedbackPos;
        Color c = Fade(YELLOW, t * 0.78f);
        DrawCircleV(p, sz * 1.1f, Fade(SKYBLUE, t * 0.16f));
        if (swipeFeedbackDirY < 0) {
            DrawTriangle((Vector2){p.x, p.y - sz}, (Vector2){p.x - sz * 0.75f, p.y + sz * 0.5f}, (Vector2){p.x + sz * 0.75f, p.y + sz * 0.5f}, c);
        } else if (swipeFeedbackDirY > 0) {
            DrawTriangle((Vector2){p.x, p.y + sz}, (Vector2){p.x + sz * 0.75f, p.y - sz * 0.5f}, (Vector2){p.x - sz * 0.75f, p.y - sz * 0.5f}, c);
        } else if (swipeFeedbackDirX < 0) {
            DrawTriangle((Vector2){p.x - sz, p.y}, (Vector2){p.x + sz * 0.5f, p.y + sz * 0.75f}, (Vector2){p.x + sz * 0.5f, p.y - sz * 0.75f}, c);
        } else if (swipeFeedbackDirX > 0) {
            DrawTriangle((Vector2){p.x + sz, p.y}, (Vector2){p.x - sz * 0.5f, p.y - sz * 0.75f}, (Vector2){p.x - sz * 0.5f, p.y + sz * 0.75f}, c);
        }
    }
}

static void DrawHUD(void) {
    float x = layout.safeX;
    float y = layout.safeY;
    float w = layout.safeW;
    float h = layout.hudHeight;

    /* Sleek dark glass HUD bar */
    DrawRectangleRounded((Rectangle){x, y, w, h}, 0.16f, 8, Fade((Color){11, 16, 36, 255}, 0.94f));
    DrawRectangleRoundedLinesEx((Rectangle){x, y, w, h}, 0.16f, 8, 1.5f, Fade(MAZE_THEMES[currentLevel].wallEdge, 0.55f));

    float leftAreaW = layout.btnMute.x - x - 18.0f;
    /* Crisp even-sized typography so bitmap font stays razor-sharp on high-DPI phones */
    int labelSize = ((int)Clamp(h * 0.17f, 12, 22) / 2) * 2;
    int valSize = ((int)Clamp(h * 0.28f, 18, 36) / 2) * 2;
    if (labelSize < 12) labelSize = 12;
    if (valSize < 18) valSize = 18;

    float padL = 16.0f;
    float row1Y = y + Clamp(h * 0.09f, 6.0f, 14.0f);

    /* Top row: SCORE | HIGH | LVL — cleanly spaced, zero crowding */
    DrawTextLeftFitted("SCORE", (int)(x + padL), (int)row1Y, labelSize, (int)(leftAreaW * 0.34f), SKYBLUE);
    DrawTextLeftFitted(TextFormat("%06d", score), (int)(x + padL), (int)(row1Y + labelSize + 2), valSize, (int)(leftAreaW * 0.37f), WHITE);

    int highX = (int)(x + padL + leftAreaW * 0.39f);
    DrawTextLeftFitted("HIGH", highX, (int)row1Y, labelSize, (int)(leftAreaW * 0.34f), GOLD);
    DrawTextLeftFitted(TextFormat("%06d", highScore), highX, (int)(row1Y + labelSize + 2), valSize, (int)(leftAreaW * 0.36f), GOLD);

    if (leftAreaW > 210) {
        int stgX = (int)(x + padL + leftAreaW * 0.77f);
        DrawTextLeftFitted("LVL", stgX, (int)row1Y, labelSize, (int)(leftAreaW * 0.22f), LIGHTGRAY);
        DrawTextLeftFitted(TextFormat("%02d", stageNumber), stgX, (int)(row1Y + labelSize + 2), valSize, (int)(leftAreaW * 0.22f), (Color){120, 255, 180, 255});
    }

    /* Bottom row: Crisp Hearts | Progress Bar | Readable Pellet Counter */
    float row2H = h * 0.34f;
    float row2CY = y + h - row2H * 0.56f;
    float heartSz = Clamp(h * 0.24f, 16.0f, 34.0f);
    for (int i = 0; i < 3; ++i) {
        DrawProceduralHeart(x + padL + heartSz * 0.5f + i * (heartSz + 8.0f), row2CY, heartSz, i < pacman.lives);
    }

    const char *pelletTxt = TextFormat("%d/%d", totalPellets - pelletsRemaining, totalPellets);
    int pelletFont = ((int)Clamp(h * 0.19f, 12, 24) / 2) * 2;
    if (pelletFont < 12) pelletFont = 12;
    int pelletTxtW = MeasureText(pelletTxt, pelletFont);
    float pelletX = x + w - 14.0f - (float)pelletTxtW;
    DrawText(pelletTxt, (int)pelletX, (int)(row2CY - pelletFont * 0.5f), pelletFont, RAYWHITE);

    float barX = x + padL + 3.0f * (heartSz + 8.0f) + 10.0f;
    float barW = fmaxf(48.0f, (pelletX - 14.0f) - barX);
    float barH = Clamp(h * 0.13f, 8.0f, 16.0f);
    float barY = row2CY - barH * 0.5f;

    DrawRectangleRounded((Rectangle){barX, barY, barW, barH}, 0.5f, 4, (Color){24, 30, 56, 255});
    if (frightenedTimer > 0.0f) {
        float ratio = Clamp(frightenedTimer / FRIGHTENED_DURATION, 0.0f, 1.0f);
        Color fc = (frightenedTimer < FRIGHTENED_FLASH_TIME && ((int)(frightenedTimer * 8) % 2 == 0)) ? WHITE : SKYBLUE;
        DrawRectangleRounded((Rectangle){barX, barY, barW * ratio, barH}, 0.5f, 4, fc);
    } else if (pacman.boostTimer > 0.0f) {
        float ratio = Clamp(pacman.boostTimer / PACMAN_BOOST_DURATION, 0.0f, 1.0f);
        DrawRectangleRounded((Rectangle){barX, barY, barW * ratio, barH}, 0.5f, 4, ORANGE);
    } else if (totalPellets > 0) {
        float eatenRatio = 1.0f - ((float)pelletsRemaining / (float)totalPellets);
        DrawRectangleRounded((Rectangle){barX, barY, barW * eatenRatio, barH}, 0.5f, 4, Fade(MAZE_THEMES[currentLevel].wallEdge, 0.85f));
    }

    /* Clean glass vector icon buttons (Mute Speaker + Pause Bars) */
    DrawRectangleRounded(layout.btnMute, 0.28f, 8, audioMuted ? Fade((Color){255, 65, 85, 255}, 0.25f) : Fade((Color){38, 56, 112, 255}, 0.82f));
    DrawRectangleRoundedLinesEx(layout.btnMute, 0.28f, 8, 1.8f, audioMuted ? (Color){255, 85, 105, 255} : Fade(SKYBLUE, 0.72f));
    DrawSpeakerIcon(layout.btnMute, audioMuted);

    DrawRectangleRounded(layout.btnPause, 0.28f, 8, Fade((Color){38, 56, 112, 255}, 0.82f));
    DrawRectangleRoundedLinesEx(layout.btnPause, 0.28f, 8, 1.8f, Fade((Color){255, 220, 70, 255}, 0.72f));
    DrawPauseIcon(layout.btnPause);

    DrawItemLegend();
}

static void DrawGameWorld(bool flashWalls, bool showDyingAnim) {
    DrawMaze(flashWalls);

    /* Clip actors to maze bounds horizontally so wrap tunnels glide smoothly */
    BeginScissorMode((int)layout.mazeX, (int)layout.mazeY, (int)layout.mazeW, (int)layout.mazeH);

    for (int i = 0; i < MAX_BONUS_ITEMS; ++i) DrawBonusItem(&bonusItems[i]);

    float t = (float)GetTime();
    float gRadius = layout.tileSize * 0.39f;
    for (int i = 0; i < MAX_GHOSTS; ++i) {
        const Ghost *g = &ghosts[i];
        bool flash = g->isFrightened && frightenedTimer < FRIGHTENED_FLASH_TIME && ((int)(frightenedTimer * 8.0f) % 2 == 0);
        DrawGhostSprite(TileToScreen(g->pos), gRadius, g->color, g->dirX, g->dirY,
                        g->isFrightened, flash, g->isEaten, t);
    }

    Vector2 pacPos = TileToScreen(pacman.pos);
    float pRadius = layout.tileSize * 0.40f;
    if (showDyingAnim) {
        float progress = 1.0f - Clamp(stateTimer / DYING_DURATION, 0.0f, 1.0f);
        float mouth = 40.0f + progress * 315.0f;
        float r = pRadius * fmaxf(0.05f, 1.0f - progress * 0.85f);
        if (mouth < 355.0f) DrawPacmanSprite(pacPos, r, pacman.rotation - 90.0f * progress, mouth, false);
    } else {
        float mouth = (pacman.dirX == 0 && pacman.dirY == 0)
            ? 24.0f
            : (10.0f + 46.0f * fabsf(sinf(pacman.mouthPhase)));
        DrawPacmanSprite(pacPos, pRadius, pacman.rotation, mouth, pacman.boostTimer > 0.0f);
    }

    DrawParticles();
    EndScissorMode();
}

/* -------------------------------------------------------------------------- */
/* UI Button Helper                                                           */
/* -------------------------------------------------------------------------- */

static bool DrawMenuButton(Rectangle rect, const char *label, Color accent, bool selected) {
    Vector2 mp = GetMousePosition();
    bool hovered = CheckCollisionPointRec(mp, rect);
    bool active = selected || hovered;

    Color bg = active ? Fade(accent, 0.25f) : Fade((Color){18, 24, 52, 255}, 0.88f);
    Color bd = active ? accent : Fade(accent, 0.42f);

    DrawRectangleRounded(rect, 0.28f, 8, bg);
    DrawRectangleRoundedLinesEx(rect, 0.28f, 8, active ? 2.5f : 1.5f, bd);

    int fsz = (int)Clamp(rect.height * 0.46f, 15, 28);
    DrawTextFitted(label,
                   (int)(rect.x + rect.width * 0.5f),
                   (int)(rect.y + (rect.height - fsz) * 0.5f),
                   fsz, (int)(rect.width - 20), active ? WHITE : RAYWHITE);

    return IsPointPressedInRect(rect);
}

/* -------------------------------------------------------------------------- */
/* Screens                                                                    */
/* -------------------------------------------------------------------------- */

static void DrawMenuScreen(void) {
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) { menuSelection = (menuSelection + 2) % 3; PlaySfx(sfxClick); }
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) { menuSelection = (menuSelection + 1) % 3; PlaySfx(sfxClick); }

    bool start = false, showRecs = false, quit = false;
    if (IsKeyPressed(KEY_ONE) || IsKeyPressed(KEY_KP_1)) start = true;
    if (IsKeyPressed(KEY_TWO) || IsKeyPressed(KEY_KP_2)) showRecs = true;
    if (IsKeyPressed(KEY_THREE) || IsKeyPressed(KEY_KP_3)) quit = true;
    if (IsKeyPressed(KEY_ENTER)) {
        if (menuSelection == 0) start = true;
        else if (menuSelection == 1) showRecs = true;
        else quit = true;
    }

    BeginDrawing();
    ClearBackground((Color){6, 8, 20, 255});
    if (texBackground.id != 0) {
        DrawTexturePro(texBackground,
                       (Rectangle){0, 0, (float)texBackground.width, (float)texBackground.height},
                       (Rectangle){0, 0, layout.screenW, layout.screenH},
                       (Vector2){0, 0}, 0.0f, Fade(WHITE, 0.24f));
    }
    DrawStarfield();

    float cx = layout.safeX + layout.safeW * 0.5f;
    float s = layout.uiScale;
    float footerH = 34.0f;
    float usableH = layout.safeH - footerH;

    /* Title */
    float titleY = layout.safeY + usableH * 0.06f;
    int titleSize = (int)Clamp(54 * s, 28, 64);
    DrawTextFitted("PAC-MAN", (int)cx + 3, (int)titleY + 3, titleSize, (int)(layout.safeW - 20), Fade(ORANGE, 0.55f));
    DrawTextFitted("PAC-MAN", (int)cx, (int)titleY, titleSize, (int)(layout.safeW - 20), (Color){255, 224, 38, 255});
    int subSize = (int)Clamp(28 * s, 16, 36);
    DrawTextFitted("DELUXE", (int)cx, (int)(titleY + titleSize * 0.94f), subSize, (int)(layout.safeW - 20), SKYBLUE);

    /* Animated attract-mode chase band (clipped smoothly, ghosts stay grouped!) */
    float chaseY = titleY + titleSize * 0.94f + subSize + Clamp(28 * s, 18, 38);
    float t = (float)GetTime();
    float span = layout.safeW * 0.80f;
    float leftEdge = cx - span * 0.5f;
    float rSz = Clamp(16 * s, 11, 21);
    float packLen = span + rSz * 16.0f;
    float runnerX = (leftEdge - rSz * 2.0f) + fmodf(t * span * 0.30f, packLen);
    BeginScissorMode((int)leftEdge, (int)(chaseY - rSz * 2.0f), (int)span, (int)(rSz * 4.0f));
    for (int p = 0; p < 10; ++p) {
        float px = leftEdge + (span / 9.0f) * p;
        if (px > runnerX + rSz) DrawCircleV((Vector2){px, chaseY}, fmaxf(2.5f, rSz * 0.22f), (Color){255, 232, 168, 255});
    }
    DrawPacmanSprite((Vector2){runnerX, chaseY}, rSz, 0.0f, 12 + 42 * fabsf(sinf(t * 14)), false);
    for (int g = 0; g < MAX_GHOSTS; ++g) {
        float gx = runnerX - (g + 1) * rSz * 2.55f;
        DrawGhostSprite((Vector2){gx, chaseY}, rSz * 0.92f, GHOST_COLORS[g], 1, 0, false, false, false, t);
    }
    EndScissorMode();

    /* High score badge */
    float badgeY = chaseY + rSz * 1.9f;
    DrawTextFitted(TextFormat("BEST SCORE: %06d", highScore), (int)cx, (int)badgeY,
                   (int)Clamp(18 * s, 13, 22), (int)(layout.safeW - 20), GOLD);

    /* Buttons — guaranteed to fit cleanly above footer! */
    float btnW = fminf(layout.safeW - 36, Clamp(340 * s, 230, 420));
    float btnH = Clamp(52 * s, 40, 62);
    float gap = Clamp(12 * s, 8, 18);
    float btnBlockH = btnH * 3 + gap * 2;
    float startY = badgeY + Clamp(34 * s, 24, 44);
    float maxStartY = layout.safeY + usableH - btnBlockH - 12.0f;
    if (startY > maxStartY) startY = maxStartY;

    if (DrawMenuButton((Rectangle){cx - btnW * 0.5f, startY, btnW, btnH}, "START GAME", (Color){255, 220, 50, 255}, menuSelection == 0)) start = true;
    if (DrawMenuButton((Rectangle){cx - btnW * 0.5f, startY + btnH + gap, btnW, btnH}, "HALL OF FAME", SKYBLUE, menuSelection == 1)) showRecs = true;
#if defined(PLATFORM_ANDROID)
    if (DrawMenuButton((Rectangle){cx - btnW * 0.5f, startY + (btnH + gap) * 2, btnW, btnH},
                       audioMuted ? "SOUND: OFF" : "SOUND: ON",
                       audioMuted ? RED : (Color){80, 255, 130, 255}, menuSelection == 2)) {
        audioMuted = !audioMuted;
        PlaySfx(sfxClick);
    }
#else
    if (DrawMenuButton((Rectangle){cx - btnW * 0.5f, startY + (btnH + gap) * 2, btnW, btnH}, "QUIT", (Color){255, 85, 100, 255}, menuSelection == 2)) quit = true;
#endif

    int footFont = (int)Clamp(13 * s, 10, 15);
    DrawTextFitted("Amirkabir University - Pure C / Raylib  |  [F11] Fullscreen  [M] Mute",
                   (int)cx, (int)(layout.safeY + layout.safeH - footFont - 10),
                   footFont, (int)(layout.safeW - 16), Fade(LIGHTGRAY, 0.72f));

    /* Quick Mute vector icon button corner */
    DrawRectangleRounded(layout.btnMute, 0.28f, 8, audioMuted ? Fade((Color){255, 65, 85, 255}, 0.25f) : Fade((Color){38, 56, 112, 255}, 0.78f));
    DrawRectangleRoundedLinesEx(layout.btnMute, 0.28f, 8, 1.6f, audioMuted ? (Color){255, 85, 105, 255} : Fade(SKYBLUE, 0.68f));
    DrawSpeakerIcon(layout.btnMute, audioMuted);
    if (IsPointPressedInRect(layout.btnMute)) { audioMuted = !audioMuted; PlaySfx(sfxClick); }

    EndDrawing();

    if (start) { PlaySfx(sfxClick); currentState = STATE_NAME_INPUT; }
    if (showRecs) { PlaySfx(sfxClick); LoadRecords(); currentState = STATE_RECORDS; }
    if (quit) applicationRunning = false;
}

static void DrawNameInputScreen(void) {
    /* Hardware keyboard input */
    int key = GetCharPressed();
    while (key > 0) {
        size_t len = strlen(playerName);
        if ((isalnum(key) || key == '_' || key == '-' || key == ' ') && len < MAX_NAME_LEN - 1) {
            playerName[len] = (key == ' ') ? '_' : (char)toupper(key);
            playerName[len + 1] = '\0';
        }
        key = GetCharPressed();
    }
    if (IsKeyPressed(KEY_BACKSPACE)) {
        size_t len = strlen(playerName);
        if (len > 0) playerName[len - 1] = '\0';
    }
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACK)) {
        PlaySfx(sfxClick);
        currentState = STATE_MENU;
        return;
    }
    if (IsKeyPressed(KEY_ENTER)) {
        SanitizeName(playerName);
        if (playerName[0] == '\0') strcpy(playerName, "PILOT");
        StartNewGame();
        return;
    }

    BeginDrawing();
    ClearBackground((Color){8, 10, 24, 255});
    DrawStarfield();

    float cx = layout.safeX + layout.safeW * 0.5f;
    float s = layout.uiScale;
    float y = layout.safeY + 26 * s;

    DrawTextFitted("PILOT CALLSIGN", (int)cx, (int)y, (int)Clamp(34 * s, 22, 42), (int)(layout.safeW - 20), (Color){255, 224, 38, 255});
    y += Clamp(54 * s, 36, 68);

    float boxW = fminf(layout.safeW - 32, Clamp(380 * s, 240, 480));
    float boxH = Clamp(56 * s, 44, 68);
    DrawRectangleRounded((Rectangle){cx - boxW * 0.5f, y, boxW, boxH}, 0.2f, 8, (Color){20, 26, 52, 255});
    DrawRectangleRoundedLinesEx((Rectangle){cx - boxW * 0.5f, y, boxW, boxH}, 0.2f, 8, 2.0f, SKYBLUE);

    bool showCursor = ((int)(GetTime() * 2.5f) % 2 == 0);
    const char *val = TextFormat("%s%s", playerName, showCursor ? "_" : "");
    DrawTextFitted(val, (int)cx, (int)(y + boxH * 0.25f), (int)Clamp(28 * s, 18, 34), (int)(boxW - 24), WHITE);
    y += boxH + Clamp(20 * s, 14, 28);

    /* Tappable On-Screen Arcade Keyboard (works everywhere, essential on Android!) */
    static const char *ROWS[4] = {
        "1234567890",
        "QWERTYUIOP",
        "ASDFGHJKL_",
        "ZXCVBNM-"
    };
    float kbMaxW = fminf(layout.safeW - 16, 540.0f);
    float keyGap = 4.0f;
    float keyW = floorf((kbMaxW - keyGap * 9.0f) / 10.0f);
    float keyH = Clamp(keyW * 1.15f, 32.0f, 54.0f);

    for (int r = 0; r < 4; ++r) {
        int n = (int)strlen(ROWS[r]);
        int cols = (r == 3) ? n + 2 : n;
        float rowW = cols * keyW + (cols - 1) * keyGap;
        float rx = cx - rowW * 0.5f;
        for (int c = 0; c < n; ++c) {
            Rectangle kr = {rx + c * (keyW + keyGap), y, keyW, keyH};
            char lbl[2] = {ROWS[r][c], '\0'};
            if (DrawMenuButton(kr, lbl, SKYBLUE, false)) {
                size_t len = strlen(playerName);
                if (len < MAX_NAME_LEN - 1) {
                    playerName[len] = ROWS[r][c];
                    playerName[len + 1] = '\0';
                    PlaySfx(sfxClick);
                }
            }
        }
        if (r == 3) {
            Rectangle delR = {rx + n * (keyW + keyGap), y, keyW * 2 + keyGap, keyH};
            if (DrawMenuButton(delR, "DEL", (Color){255, 110, 100, 255}, false)) {
                size_t len = strlen(playerName);
                if (len > 0) playerName[len - 1] = '\0';
                PlaySfx(sfxClick);
            }
        }
        y += keyH + keyGap + 2.0f;
    }

    y += 14.0f;
    float actW = fminf((layout.safeW - 40) * 0.48f, 200.0f);
    float actH = Clamp(50 * s, 42, 60);
    if (DrawMenuButton((Rectangle){cx - actW - 6, y, actW, actH}, "BACK", LIGHTGRAY, false)) {
        PlaySfx(sfxClick);
        currentState = STATE_MENU;
    }
    if (DrawMenuButton((Rectangle){cx + 6, y, actW, actH}, "LAUNCH!", (Color){80, 255, 140, 255}, true)) {
        SanitizeName(playerName);
        if (playerName[0] == '\0') strcpy(playerName, "PILOT");
        StartNewGame();
    }

    EndDrawing();
}

static void DrawRecordsScreen(void) {
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_BACK)) {
        PlaySfx(sfxClick);
        currentState = STATE_MENU;
        return;
    }

    BeginDrawing();
    ClearBackground((Color){7, 9, 22, 255});
    DrawStarfield();

    float cx = layout.safeX + layout.safeW * 0.5f;
    float s = layout.uiScale;
    float topY = layout.safeY + 18 * s;

    DrawTextFitted("HALL OF FAME", (int)cx, (int)topY, (int)Clamp(36 * s, 22, 44), (int)(layout.safeW - 20), GOLD);

    float tableX = layout.safeX + 10;
    float tableW = layout.safeW - 20;
    float rowY = topY + Clamp(56 * s, 38, 68);
    int hdrSize = (int)Clamp(16 * s, 11, 18);

    DrawRectangleRounded((Rectangle){tableX, rowY, tableW, 30}, 0.2f, 4, Fade((Color){40, 60, 120, 255}, 0.6f));
    DrawTextLeftFitted("RANK", (int)(tableX + 8), (int)(rowY + 7), hdrSize, (int)(tableW * 0.14f), SKYBLUE);
    DrawTextLeftFitted("PILOT", (int)(tableX + tableW * 0.14f), (int)(rowY + 7), hdrSize, (int)(tableW * 0.38f), SKYBLUE);
    DrawTextLeftFitted("SCORE", (int)(tableX + tableW * 0.52f), (int)(rowY + 7), hdrSize, (int)(tableW * 0.20f), SKYBLUE);
    DrawTextLeftFitted("LVL", (int)(tableX + tableW * 0.72f), (int)(rowY + 7), hdrSize, (int)(tableW * 0.10f), SKYBLUE);
    DrawTextLeftFitted("DATE", (int)(tableX + tableW * 0.81f), (int)(rowY + 7), hdrSize, (int)(tableW * 0.18f), SKYBLUE);

    rowY += 38;
    float btnSpace = 78.0f;
    float avail = (layout.safeY + layout.safeH - btnSpace) - rowY;
    int maxShow = (int)Clamp(floorf(avail / 34.0f), 5, 10);
    int rowH = (int)Clamp(avail / (float)maxShow, 26, 40);
    int rowFont = (int)Clamp(rowH * 0.52f, 11, 18);

    int limit = (recordCount < maxShow) ? recordCount : maxShow;
    for (int i = 0; i < limit; ++i) {
        Color c = (i == 0) ? GOLD : (i == 1 ? LIGHTGRAY : (i == 2 ? (Color){225, 150, 75, 255} : WHITE));
        if (i % 2 == 0) {
            DrawRectangle((int)tableX, (int)rowY, (int)tableW, rowH - 2, Fade(WHITE, 0.04f));
        }
        DrawTextLeftFitted(TextFormat("#%d", i + 1), (int)(tableX + 8), (int)(rowY + 6), rowFont, (int)(tableW * 0.12f), c);
        DrawTextLeftFitted(records[i].name, (int)(tableX + tableW * 0.14f), (int)(rowY + 6), rowFont, (int)(tableW * 0.36f), c);
        DrawTextLeftFitted(TextFormat("%06d", records[i].score), (int)(tableX + tableW * 0.52f), (int)(rowY + 6), rowFont, (int)(tableW * 0.19f), c);
        DrawTextLeftFitted(TextFormat("%d", records[i].level), (int)(tableX + tableW * 0.72f), (int)(rowY + 6), rowFont, (int)(tableW * 0.09f), c);
        DrawTextLeftFitted(records[i].date, (int)(tableX + tableW * 0.81f), (int)(rowY + 6), (int)fmaxf(9, rowFont - 2), (int)(tableW * 0.18f), Fade(c, 0.85f));
        rowY += rowH;
    }

    if (recordCount == 0) {
        DrawTextFitted("No scores yet — play a round!", (int)cx, (int)(layout.safeY + layout.safeH * 0.48f),
                       (int)Clamp(18 * s, 14, 22), (int)(tableW - 20), GRAY);
    }

    float bw = fminf(layout.safeW - 40, 260);
    float bh = 48;
    if (DrawMenuButton((Rectangle){cx - bw * 0.5f, layout.safeY + layout.safeH - bh - 12, bw, bh}, "BACK TO MENU", SKYBLUE, true)) {
        PlaySfx(sfxClick);
        currentState = STATE_MENU;
    }

    EndDrawing();
}

static void DrawPauseOverlay(void) {
    DrawRectangle(0, 0, (int)layout.screenW, (int)layout.screenH, Fade(BLACK, 0.72f));

    float cx = layout.safeX + layout.safeW * 0.5f;
    float cy = layout.safeY + layout.safeH * 0.5f;
    float s = layout.uiScale;

    float cardW = fminf(layout.safeW - 36, Clamp(340 * s, 250, 420));
    float cardH = Clamp(290 * s, 250, 340);
    Rectangle card = {cx - cardW * 0.5f, cy - cardH * 0.5f, cardW, cardH};
    DrawRectangleRounded(card, 0.12f, 8, (Color){14, 18, 40, 248});
    DrawRectangleRoundedLinesEx(card, 0.12f, 8, 2.0f, YELLOW);

    DrawTextFitted("PAUSED", (int)cx, (int)(card.y + 18), (int)Clamp(34 * s, 24, 40), (int)(cardW - 24), YELLOW);

    float bw = cardW - 48;
    float bh = Clamp(48 * s, 40, 56);
    float by = card.y + Clamp(78 * s, 66, 90);
    float gap = 12;

    if (DrawMenuButton((Rectangle){cx - bw * 0.5f, by, bw, bh}, "RESUME", (Color){80, 255, 140, 255}, pauseSelection == 0)) {
        PlaySfx(sfxClick);
        currentState = STATE_PLAYING;
    }
    if (DrawMenuButton((Rectangle){cx - bw * 0.5f, by + bh + gap, bw, bh}, "RESTART", SKYBLUE, pauseSelection == 1)) {
        PlaySfx(sfxClick);
        StartNewGame();
    }
    if (DrawMenuButton((Rectangle){cx - bw * 0.5f, by + (bh + gap) * 2, bw, bh}, "MAIN MENU", (Color){255, 95, 110, 255}, pauseSelection == 2)) {
        PlaySfx(sfxClick);
        currentState = STATE_MENU;
    }
}

static void DrawGameOverOverlay(void) {
    DrawRectangle(0, 0, (int)layout.screenW, (int)layout.screenH, Fade((Color){18, 4, 8, 255}, 0.82f));

    float cx = layout.safeX + layout.safeW * 0.5f;
    float cy = layout.safeY + layout.safeH * 0.5f;
    float s = layout.uiScale;

    float cardW = fminf(layout.safeW - 32, Clamp(360 * s, 260, 440));
    float cardH = Clamp(350 * s, 300, 420);
    Rectangle card = {cx - cardW * 0.5f, cy - cardH * 0.5f, cardW, cardH};
    DrawRectangleRounded(card, 0.10f, 8, (Color){18, 12, 28, 250});
    DrawRectangleRoundedLinesEx(card, 0.10f, 8, 2.5f, isNewRecord ? GOLD : (Color){255, 65, 85, 255});

    DrawTextFitted(isNewRecord ? "NEW RECORD!" : "GAME OVER",
                   (int)cx, (int)(card.y + 18),
                   (int)Clamp(34 * s, 24, 42), (int)(cardW - 24),
                   isNewRecord ? GOLD : (Color){255, 75, 90, 255});

    float statY = card.y + Clamp(68 * s, 56, 82);
    int statF = (int)Clamp(20 * s, 15, 24);
    DrawTextFitted(TextFormat("SCORE: %06d", score), (int)cx, (int)statY, statF, (int)(cardW - 24), WHITE);
    DrawTextFitted(TextFormat("BEST: %06d   STAGE: %d", highScore, stageNumber),
                   (int)cx, (int)(statY + statF + 6), (int)fmaxf(12, statF - 4), (int)(cardW - 24), SKYBLUE);
    DrawTextFitted(TextFormat("GHOSTS EATEN: %d", ghostsEatenTotal),
                   (int)cx, (int)(statY + statF * 2 + 12), (int)fmaxf(11, statF - 5), (int)(cardW - 24), LIGHTGRAY);

    float bw = cardW - 48;
    float bh = Clamp(46 * s, 38, 54);
    float by = statY + statF * 3 + 28;
    float gap = 10;

    if (DrawMenuButton((Rectangle){cx - bw * 0.5f, by, bw, bh}, "PLAY AGAIN", (Color){255, 220, 50, 255}, gameOverSelection == 0)) {
        PlaySfx(sfxClick);
        StartNewGame();
    }
    if (DrawMenuButton((Rectangle){cx - bw * 0.5f, by + bh + gap, bw, bh}, "HALL OF FAME", SKYBLUE, gameOverSelection == 1)) {
        PlaySfx(sfxClick);
        LoadRecords();
        currentState = STATE_RECORDS;
    }
    if (DrawMenuButton((Rectangle){cx - bw * 0.5f, by + (bh + gap) * 2, bw, bh}, "MAIN MENU", LIGHTGRAY, gameOverSelection == 2)) {
        PlaySfx(sfxClick);
        currentState = STATE_MENU;
    }
}

/* -------------------------------------------------------------------------- */
/* Assets & Audio                                                             */
/* -------------------------------------------------------------------------- */

static Texture2D LoadEmbeddedTexture(const unsigned char *data, int dataSize) {
    Image img = LoadImageFromMemory(".png", data, dataSize);
    if (img.data == NULL) return (Texture2D){0};
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    if (tex.id != 0) SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
    return tex;
}

#if !defined(EMBED_DESKTOP_ASSETS)
static Texture2D LoadOptimizedTexture(const char *path, int maxDim) {
    int fileSize = 0;
    unsigned char *raw = LoadFileData(path, &fileSize);
    if (!raw || fileSize <= 0) return (Texture2D){0};
    Image img = LoadImageFromMemory(".png", raw, fileSize);
    UnloadFileData(raw);
    if (img.data == NULL) return (Texture2D){0};
    if (img.width > maxDim || img.height > maxDim) {
        if (img.width >= img.height) {
            int nw = maxDim;
            int nh = (int)((float)img.height * ((float)maxDim / (float)img.width));
            if (nh < 1) nh = 1;
            ImageResize(&img, nw, nh);
        } else {
            int nh = maxDim;
            int nw = (int)((float)img.width * ((float)maxDim / (float)img.height));
            if (nw < 1) nw = 1;
            ImageResize(&img, nw, nh);
        }
    }
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    if (tex.id != 0) SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
    return tex;
}
#endif

static void LoadAssets(void) {
    /* Load ALL game item icons from embedded pure C memory buffers (100% standalone!) */
    texHeart = LoadEmbeddedTexture(ICON_HEART_PNG, ICON_HEART_PNG_LEN);
    texPower = LoadEmbeddedTexture(ICON_POWER_PNG, ICON_POWER_PNG_LEN);
    texPepper = LoadEmbeddedTexture(ICON_PEPPER_PNG, ICON_PEPPER_PNG_LEN);
    texApple = LoadEmbeddedTexture(ICON_APPLE_PNG, ICON_APPLE_PNG_LEN);
    texBerry = LoadEmbeddedTexture(ICON_BERRY_PNG, ICON_BERRY_PNG_LEN);
    texMushroom = LoadEmbeddedTexture(ICON_MUSHROOM_PNG, ICON_MUSHROOM_PNG_LEN);

    /* Menu backdrop (embedded on desktop so single-file EXE looks great!) */
#if defined(EMBED_DESKTOP_ASSETS)
    {
        int bgLen = (int)(_binary_background_menu_png_end - _binary_background_menu_png_start);
        texBackground = LoadEmbeddedTexture(_binary_background_menu_png_start, bgLen);
    }
#else
    texBackground = LoadOptimizedTexture("background_menu.png", 960);
#endif

    if (hasAudioDevice) {
#if defined(EMBED_DESKTOP_ASSETS)
        const unsigned char *starts[TRACK_COUNT] = {
            _binary_music_menu_mp3_start,
            _binary_music_level1_mp3_start,
            _binary_music_level2_mp3_start,
            _binary_music_hunt_mp3_start,
            _binary_music_records_mp3_start,
            _binary_music_gameover_mp3_start
        };
        const unsigned char *ends[TRACK_COUNT] = {
            _binary_music_menu_mp3_end,
            _binary_music_level1_mp3_end,
            _binary_music_level2_mp3_end,
            _binary_music_hunt_mp3_end,
            _binary_music_records_mp3_end,
            _binary_music_gameover_mp3_end
        };
        for (int i = 0; i < TRACK_COUNT; ++i) {
            int dataLen = (int)(ends[i] - starts[i]);
            musicTracks[i] = LoadMusicStreamFromMemory(".mp3", starts[i], dataLen);
            musicTracks[i].looping = true;
            trackLoaded[i] = (musicTracks[i].frameCount > 0);
        }
#else
        static const char *TRACK_FILES[TRACK_COUNT] = {
            "music_menu.mp3",
            "music_level1.mp3",
            "music_level2.mp3",
            "music_hunt.mp3",
            "music_records.mp3",
            "music_gameover.mp3"
        };
        static const char *FALLBACK_FILES[TRACK_COUNT] = {
            "menu.mp3",
            "game.mp3",
            "game.mp3",
            "game.mp3",
            "menu.mp3",
            "menu.mp3"
        };
        for (int i = 0; i < TRACK_COUNT; ++i) {
            int dataLen = 0;
            trackLoaded[i] = false;
            trackData[i] = LoadFileData(TRACK_FILES[i], &dataLen);
            if (!trackData[i] || dataLen <= 0) {
                trackData[i] = LoadFileData(FALLBACK_FILES[i], &dataLen);
            }
            if (trackData[i] && dataLen > 0) {
                /* Keep trackData[i] alive while streaming from APK memory on Android! */
                musicTracks[i] = LoadMusicStreamFromMemory(".mp3", trackData[i], dataLen);
                musicTracks[i].looping = true;
                trackLoaded[i] = (musicTracks[i].frameCount > 0);
            }
        }
#endif
    }
}

static void SetAudioForState(void) {
    if (!hasAudioDevice) return;
    SetMasterVolume(audioMuted ? 0.0f : 1.0f);

    MusicTrackId desired = TRACK_MENU;
    float targetVol = 0.34f;

    switch (currentState) {
        case STATE_MENU:
        case STATE_NAME_INPUT:
            desired = TRACK_MENU;
            targetVol = 0.36f;
            break;

        case STATE_RECORDS:
            desired = TRACK_RECORDS;
            targetVol = 0.34f;
            break;

        case STATE_GAME_OVER:
            desired = TRACK_GAMEOVER;
            targetVol = 0.36f;
            break;

        case STATE_PAUSED:
            /* Keep current gameplay track gently ducked! */
            desired = (activeTrack >= TRACK_LEVEL1 && activeTrack <= TRACK_HUNT) ? activeTrack : TRACK_LEVEL1;
            targetVol = 0.12f;
            break;

        case STATE_READY:
        case STATE_PLAYING:
        case STATE_LEVEL_CLEAR:
            if (frightenedTimer > 0.0f && currentState == STATE_PLAYING) {
                desired = TRACK_HUNT;
                targetVol = 0.38f;
            } else {
                desired = ((currentLevel % 2) == 0) ? TRACK_LEVEL1 : TRACK_LEVEL2;
                targetVol = 0.32f;
            }
            break;

        case STATE_DYING:
            /* Briefly duck music so death jingle cuts through clearly */
            desired = (activeTrack >= TRACK_LEVEL1 && activeTrack <= TRACK_HUNT) ? activeTrack : TRACK_LEVEL1;
            targetVol = 0.06f;
            break;
    }

    if (desired != activeTrack) {
        if (activeTrack >= 0 && activeTrack < TRACK_COUNT && trackLoaded[activeTrack]) {
            if (IsMusicStreamPlaying(musicTracks[activeTrack])) {
                StopMusicStream(musicTracks[activeTrack]);
            }
        }
        activeTrack = desired;
        if (activeTrack >= 0 && activeTrack < TRACK_COUNT && trackLoaded[activeTrack]) {
            PlayMusicStream(musicTracks[activeTrack]);
            SetMusicVolume(musicTracks[activeTrack], targetVol);
        }
    }

    if (activeTrack >= 0 && activeTrack < TRACK_COUNT && trackLoaded[activeTrack]) {
        if (!IsMusicStreamPlaying(musicTracks[activeTrack])) {
            PlayMusicStream(musicTracks[activeTrack]);
        }
        SetMusicVolume(musicTracks[activeTrack], targetVol);
        UpdateMusicStream(musicTracks[activeTrack]);
    }
}

static void Cleanup(void) {
    for (int i = 0; i < TRACK_COUNT; ++i) {
        if (trackLoaded[i]) {
            StopMusicStream(musicTracks[i]);
            UnloadMusicStream(musicTracks[i]);
            trackLoaded[i] = false;
        }
        if (trackData[i]) {
            UnloadFileData(trackData[i]);
            trackData[i] = NULL;
        }
    }
    UnloadSynthSFX();
    if (hasAudioDevice) CloseAudioDevice();

    if (texHeart.id) UnloadTexture(texHeart);
    if (texPower.id) UnloadTexture(texPower);
    if (texPepper.id) UnloadTexture(texPepper);
    if (texApple.id) UnloadTexture(texApple);
    if (texBerry.id) UnloadTexture(texBerry);
    if (texMushroom.id) UnloadTexture(texMushroom);
    if (texBackground.id) UnloadTexture(texBackground);
    CloseWindow();
}

/* -------------------------------------------------------------------------- */
/* Main Entry                                                                 */
/* -------------------------------------------------------------------------- */

int main(void) {
#if defined(PLATFORM_ANDROID)
    SetConfigFlags(FLAG_FULLSCREEN_MODE);
    InitWindow(0, 0, "Pac-Man Deluxe");
#else
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
    InitWindow(DEFAULT_WIN_WIDTH, DEFAULT_WIN_HEIGHT, "Pac-Man Deluxe - Pure C / Raylib");
    SetWindowMinSize(MIN_WIN_WIDTH, MIN_WIN_HEIGHT);
    {
        /* Fit window comfortably above taskbar even on 1366x768 laptops! */
        int mon = GetCurrentMonitor();
        int mw = GetMonitorWidth(mon);
        int mh = GetMonitorHeight(mon);
        if (mw > 0 && mh > 0) {
            int ww = (DEFAULT_WIN_WIDTH > mw - 60) ? (mw - 60) : DEFAULT_WIN_WIDTH;
            int wh = (DEFAULT_WIN_HEIGHT > mh - 104) ? (mh - 104) : DEFAULT_WIN_HEIGHT;
            if (ww < MIN_WIN_WIDTH) ww = MIN_WIN_WIDTH;
            if (wh < MIN_WIN_HEIGHT) wh = MIN_WIN_HEIGHT;
            SetWindowSize(ww, wh);
            SetWindowPosition((mw - ww) / 2, (mh - wh) / 2 - 14);
        }
    }
#endif

    SetTargetFPS(60);
    SetExitKey(KEY_NULL);
    SetRandomSeed((unsigned int)time(NULL));

    InitStoragePath();
    InitAudioDevice();
    hasAudioDevice = IsAudioDeviceReady();
    InitSynthSFX();
    InitStars();
    LoadAssets();
    LoadRecords();
    ComputeLayout();
    LoadLevel(0, false, false);
    currentState = STATE_MENU;
    SetAudioForState();

    while (applicationRunning && !WindowShouldClose()) {
        float dt = fminf(GetFrameTime(), 1.0f / 30.0f);
        if (swipeFeedbackTimer > 0.0f) swipeFeedbackTimer = fmaxf(0.0f, swipeFeedbackTimer - dt);
        UpdateTouchEdge();
        ComputeLayout();

        /* Global audio mute shortcut (never conflicts with pause menu!) */
        if (IsKeyPressed(KEY_M) && currentState != STATE_NAME_INPUT) {
            audioMuted = !audioMuted;
        }
#if !defined(PLATFORM_ANDROID)
        if (IsKeyPressed(KEY_F11)) {
            ToggleBorderlessWindowed();
            ComputeLayout();
        }
#endif

        switch (currentState) {
            case STATE_MENU:
                DrawMenuScreen();
                break;

            case STATE_NAME_INPUT:
                DrawNameInputScreen();
                break;

            case STATE_READY:
                stateTimer -= dt;
                if (IsPointPressedInRect(layout.btnMute)) audioMuted = !audioMuted;
                if (stateTimer <= 0.0f) {
                    currentState = STATE_PLAYING;
                }
                BeginDrawing();
                ClearBackground(MAZE_THEMES[currentLevel].bg);
                DrawGameWorld(false, false);
                DrawHUD();
                DrawTouchDPad();
                {
                    float cx = layout.mazeX + layout.mazeW * 0.5f;
                    float cy = layout.mazeY + layout.mazeH * 0.56f;
                    DrawTextFitted(TextFormat("STAGE %d - %s", stageNumber, MAZE_THEMES[currentLevel].name),
                                   (int)cx, (int)(layout.mazeY + layout.mazeH * 0.24f),
                                   (int)Clamp(layout.tileSize * 0.45f, 12, 22), (int)(layout.mazeW - 16), SKYBLUE);
                    DrawTextFitted("READY!", (int)cx, (int)cy,
                                   (int)Clamp(layout.tileSize * 0.90f, 20, 44), (int)(layout.mazeW - 16), GOLD);
                }
                EndDrawing();
                break;

            case STATE_PLAYING:
                if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACK) ||
                    IsPointPressedInRect(layout.btnPause)) {
                    pauseSelection = 0;
                    PlaySfx(sfxClick);
                    currentState = STATE_PAUSED;
                }
                if (IsPointPressedInRect(layout.btnMute)) {
                    audioMuted = !audioMuted;
                    PlaySfx(sfxClick);
                }

                if (currentState == STATE_PLAYING) {
                    UpdateGameplay(dt);
                }

                BeginDrawing();
                ClearBackground(MAZE_THEMES[currentLevel].bg);
                {
                    float shakeMag = screenShake * screenShake * layout.tileSize * 0.35f;
                    Camera2D cam = {0};
                    cam.zoom = 1.0f;
                    if (shakeMag > 0.2f) {
                        cam.offset = (Vector2){
                            (float)GetRandomValue(-100, 100) / 100.0f * shakeMag,
                            (float)GetRandomValue(-100, 100) / 100.0f * shakeMag
                        };
                    }
                    BeginMode2D(cam);
                    DrawGameWorld(false, false);
                    UpdateAndDrawFloatingTexts(dt, currentState == STATE_PLAYING);
                    EndMode2D();
                }
                DrawHUD();
                DrawTouchDPad();
                EndDrawing();
                break;

            case STATE_DYING:
                stateTimer -= dt;
                UpdateParticles(dt);
                if (stateTimer <= 0.0f) {
                    if (pacman.lives <= 0) {
                        SaveRecord(playerName, score, stageNumber);
                        gameOverSelection = 0;
                        currentState = STATE_GAME_OVER;
                    } else {
                        ResetPacmanPosition();
                        ResetGhosts();
                        frightenedTimer = 0.0f;
                        ghostComboScore = GHOST_SCORE_START;
                        stateTimer = READY_DURATION;
                        currentState = STATE_READY;
                        PlaySfx(sfxReady);
                    }
                }
                BeginDrawing();
                ClearBackground(MAZE_THEMES[currentLevel].bg);
                DrawGameWorld(false, true);
                UpdateAndDrawFloatingTexts(dt, true);
                DrawHUD();
                DrawTouchDPad();
                EndDrawing();
                break;

            case STATE_LEVEL_CLEAR:
                stateTimer -= dt;
                UpdateParticles(dt);
                if (stateTimer <= 0.0f) {
                    stageNumber++;
                    LoadLevel(currentLevel + 1, true, true);
                }
                BeginDrawing();
                ClearBackground(MAZE_THEMES[currentLevel].bg);
                DrawGameWorld(((int)(stateTimer * 6.0f) % 2 == 0), false);
                UpdateAndDrawFloatingTexts(dt, true);
                DrawHUD();
                DrawTouchDPad();
                DrawTextFitted("MAZE CLEARED!",
                               (int)(layout.mazeX + layout.mazeW * 0.5f),
                               (int)(layout.mazeY + layout.mazeH * 0.45f),
                               (int)Clamp(layout.tileSize * 0.85f, 20, 42),
                               (int)(layout.mazeW - 16), GOLD);
                EndDrawing();
                break;

            case STATE_PAUSED:
                if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) { pauseSelection = (pauseSelection + 2) % 3; PlaySfx(sfxClick); }
                if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) { pauseSelection = (pauseSelection + 1) % 3; PlaySfx(sfxClick); }
                if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACK)) {
                    PlaySfx(sfxClick);
                    currentState = STATE_PLAYING;
                } else if (IsKeyPressed(KEY_Q)) {
                    PlaySfx(sfxClick);
                    currentState = STATE_MENU;
                } else if (IsKeyPressed(KEY_ENTER)) {
                    PlaySfx(sfxClick);
                    if (pauseSelection == 0) currentState = STATE_PLAYING;
                    else if (pauseSelection == 1) StartNewGame();
                    else currentState = STATE_MENU;
                }
                BeginDrawing();
                ClearBackground(MAZE_THEMES[currentLevel].bg);
                DrawGameWorld(false, false);
                DrawHUD();
                DrawPauseOverlay();
                EndDrawing();
                break;

            case STATE_GAME_OVER:
                if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) { gameOverSelection = (gameOverSelection + 2) % 3; PlaySfx(sfxClick); }
                if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) { gameOverSelection = (gameOverSelection + 1) % 3; PlaySfx(sfxClick); }
                if (IsKeyPressed(KEY_R)) { StartNewGame(); }
                else if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACK)) {
                    PlaySfx(sfxClick);
                    currentState = STATE_MENU;
                } else if (IsKeyPressed(KEY_ENTER)) {
                    PlaySfx(sfxClick);
                    if (gameOverSelection == 0) StartNewGame();
                    else if (gameOverSelection == 1) { LoadRecords(); currentState = STATE_RECORDS; }
                    else currentState = STATE_MENU;
                }
                BeginDrawing();
                ClearBackground(MAZE_THEMES[currentLevel].bg);
                DrawGameWorld(false, false);
                DrawHUD();
                DrawGameOverOverlay();
                EndDrawing();
                break;

            case STATE_RECORDS:
                DrawRecordsScreen();
                break;
        }

        SetAudioForState();
    }

    Cleanup();
    return 0;
}
