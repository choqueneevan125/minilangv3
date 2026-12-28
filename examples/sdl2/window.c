/* Module MiniLang "window" : une fenêtre SDL2 */
#include <SDL.h>
#include <minilang_api.h>

static SDL_Window *win;
static SDL_Renderer *ren;
static int running;

static void shutdown_window(void) {
    if (ren) SDL_DestroyRenderer(ren);
    if (win) SDL_DestroyWindow(win);
    ren = NULL;
    win = NULL;
    running = 0;
    SDL_Quit();
}

/* appelée par dlclose : la fenêtre est fermée même sans win_close() */
__attribute__((destructor)) static void on_unload(void) {
    if (win) shutdown_window();
}

static void need_window(ml_ctx *ctx) {
    if (!win) ml_error(ctx, "aucune fenetre : appeler window() d'abord");
}

static Uint8 channel(int v) {
    return v < 0 ? 0 : v > 255 ? 255 : v;
}

/* window(titre, largeur, hauteur) */
static ml_value window(ml_ctx *ctx, const ml_value *argv) {
    int w = argv[1].as.i, h = argv[2].as.i;
    if (win) ml_error(ctx, "une fenetre est deja ouverte");
    if (w < 1 || h < 1 || w > 8192 || h > 8192) ml_error(ctx, "taille de fenetre invalide");
    if (SDL_Init(SDL_INIT_VIDEO) != 0) ml_error(ctx, SDL_GetError());
    win = SDL_CreateWindow(argv[0].as.s, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, 0);
    if (!win) ml_error(ctx, SDL_GetError());
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) ml_error(ctx, SDL_GetError());
    running = 1;
    return ml_void();
}

/* traite les événements ; false après un clic sur la croix */
static ml_value win_running(ml_ctx *ctx, const ml_value *argv) {
    (void)argv;
    need_window(ctx);
    SDL_Event e;
    while (SDL_PollEvent(&e))
        if (e.type == SDL_QUIT) running = 0;
    return ml_bool(running);
}

/* win_key("Left"), win_key("Escape"), win_key("Space")... */
static ml_value win_key(ml_ctx *ctx, const ml_value *argv) {
    need_window(ctx);
    SDL_Scancode code = SDL_GetScancodeFromName(argv[0].as.s);
    if (code == SDL_SCANCODE_UNKNOWN) ml_error(ctx, "nom de touche inconnu");
    return ml_bool(SDL_GetKeyboardState(NULL)[code]);
}

static ml_value win_clear(ml_ctx *ctx, const ml_value *argv) {
    need_window(ctx);
    SDL_SetRenderDrawColor(ren, channel(argv[0].as.i), channel(argv[1].as.i), channel(argv[2].as.i), 255);
    SDL_RenderClear(ren);
    return ml_void();
}

/* win_rect(x, y, largeur, hauteur, r, g, b) */
static ml_value win_rect(ml_ctx *ctx, const ml_value *argv) {
    need_window(ctx);
    SDL_Rect r = { argv[0].as.i, argv[1].as.i, argv[2].as.i, argv[3].as.i };
    SDL_SetRenderDrawColor(ren, channel(argv[4].as.i), channel(argv[5].as.i), channel(argv[6].as.i), 255);
    SDL_RenderFillRect(ren, &r);
    return ml_void();
}

/* affiche l'image puis attend ~16 ms */
static ml_value win_present(ml_ctx *ctx, const ml_value *argv) {
    (void)argv;
    need_window(ctx);
    SDL_RenderPresent(ren);
    SDL_Delay(16);
    return ml_void();
}

static ml_value win_close(ml_ctx *ctx, const ml_value *argv) {
    (void)argv;
    need_window(ctx);
    shutdown_window();
    return ml_void();
}

ML_MODULE(m) {
    ml_register(m, "window", window, "void(str,int,int)");
    ml_register(m, "win_running", win_running, "bool()");
    ml_register(m, "win_key", win_key, "bool(str)");
    ml_register(m, "win_clear", win_clear, "void(int,int,int)");
    ml_register(m, "win_rect", win_rect, "void(int,int,int,int,int,int,int)");
    ml_register(m, "win_present", win_present, "void()");
    ml_register(m, "win_close", win_close, "void()");
}
