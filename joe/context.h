/* Shared in-editor context menu for the macOS GUI and terminal frontend. */
#ifndef MIJOE_CONTEXT_H
#define MIJOE_CONTEXT_H
#if defined(__APPLE__) && defined(MIJOE_PORTABLE_MACOS)
int mj_context_open(int x, int y);
int mj_context_directory(BW *bw, const char *path);
int mj_context_active(void);
int mj_context_kind(void);
int mj_context_count(void);
int mj_context_selected(void);
int mj_context_top(void);
int mj_context_render(Screen *screen);
int mj_context_mouse(int event, int x, int y);
int mj_context_key(int key);
int mj_context_input(va_list args);
char *vim_context_selection(BW *bw);
int vim_context_action(BW *bw, int action, const char *utf8);
int vim_context_open_file(BW *bw, const char *path);
#endif
#endif
