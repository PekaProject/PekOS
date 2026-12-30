#ifndef PEKA_APP_H
#define PEKA_APP_H
#include <stdio.h>
#include <string.h>

/* Optional metadata in the page reserved by d2cc. It grants no permissions. */
enum { D2_CONSOLE, D2_WINDOW, D2_FULLSCREEN, D2_TOOL };
enum {
  D2_APP_PROGRAM,
  D2_APP_CALC,
  D2_APP_CLOCK,
  D2_APP_EDIT,
  D2_APP_PAINT,
  D2_APP_IMAGE,
  D2_APP_SOUND,
  D2_APP_TERM,
  D2_APP_JOY,
  D2_APP_HELP,
  D2_APP_SETTINGS,
  D2_APP_ICONS
};
typedef struct {
  char magic[4];
  unsigned char version, kind, icon, reserved;
  char title[56];
} d2_app;

typedef struct {
  unsigned char head[17 + 16];
  d2_app item;
} d2_app_header;

static inline int d2_app_decode(const d2_app_header *header, d2_app *info) {
  const unsigned char *head = header->head;
  d2_app item = header->item;
  int ok = !memcmp(head, "D2IR", 4) && head[4] >= 2 && head[4] <= 4 &&
           (head[13] >= 80 || head[14] || head[15] || head[16]) &&
           !memcmp(item.magic, "D2AP", 4) && item.version == 1 &&
           !item.reserved && item.kind <= D2_TOOL && item.icon < D2_APP_ICONS &&
           item.title[0] && memchr(item.title, 0, sizeof(item.title));
  if (!ok)
    return 0;
  for (const char *s = item.title; *s; s++)
    if ((unsigned char)*s < 32)
      return 0;
  *info = item;
  return 1;
}

static inline int d2_lua_path(const char *path) {
  const char *ext = strrchr(path, '.');
  return ext && !strcasecmp(ext, ".lua");
}

/* A single source file can declare its launch mode on the first line. */
static inline int d2_source_kind(FILE *f) {
  char line[128] = {0};

  if (!fgets(line, sizeof(line), f))
    return D2_CONSOLE;

  char *p = line;

  // UTF-8 BOM
  if (!memcmp(p, "\xef\xbb\xbf", 3))
    p += 3;

  while (*p == ' ' || *p == '\t')
    p++;

  if (*p == ';')
    p++;
  else if (!strncmp(p, "//", 2) || !strncmp(p, "--", 2))
    p += 2;
  else
    return D2_CONSOLE;

  while (*p == ' ' || *p == '\t')
    p++;

  char *end = p + strlen(p);

  while (end > p && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' ||
                     end[-1] == '\n'))
    *--end = '\0';

  if (!strcmp(p, "@window"))
    return D2_WINDOW;

  if (!strcmp(p, "@fullscreen"))
    return D2_FULLSCREEN;

  return D2_CONSOLE;
}

static inline int d2_app_info(const char *path, d2_app *info) {
  FILE *f = fopen(path, "rb");
  if (!f)
    return 0;
  if (d2_lua_path(path)) {
    int kind = d2_source_kind(f);
    fclose(f);
    const char *name = strrchr(path, '/');
    name = name ? name + 1 : path;
    *info = (d2_app){{'D', '2', 'A', 'P'}, 1, kind, 0, 0, {0}};
    snprintf(info->title, sizeof(info->title), "%s", name);
    return 1;
  }
  d2_app_header header;
  int ok = fread(&header, 1, sizeof(header), f) == sizeof(header);
  fclose(f);
  return ok && d2_app_decode(&header, info);
}
#endif
