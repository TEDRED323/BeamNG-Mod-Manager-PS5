#include <arpa/inet.h>
#include <dirent.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

#define PORT 8642
#define TITLE "BMGR00001"
#ifndef DATA
#define DATA "/data"
#endif
#define ON DATA "/beamng_mods"
#define OFF DATA "/beamng_mods_off"

#define ASSET(n, f) __asm__(".section .rodata\n.global " #n "\n.global " #n "_end\n" \
  #n ":\n.incbin \"" f "\"\n" #n "_end:\n.previous\n"); extern const char n[], n##_end[]
ASSET(page, "page.html");

static const char *AREAS[] = {"", "repo", "unpacked"};

#ifdef __PROSPERO__
#include <ps5/kernel.h>
ASSET(icon, "icon0.png");
ASSET(param, "param.json");
int sceAppInstUtilInitialize(void);
int sceAppInstUtilAppInstallAll(void *);
int sceKernelSendNotificationRequest(int, void *, size_t, int);

static void notify(const char *s) {
  struct { char pad[45]; char msg[3075]; } r = {0};
  snprintf(r.msg, sizeof r.msg, "%s", s);
  sceKernelSendNotificationRequest(0, &r, sizeof r, 0);
}

static int put_file(const char *p, const char *a, const char *b) {
  FILE *f = fopen(p, "w");
  if (!f) return -1;
  int ok = fwrite(a, 1, b - a, f) == (size_t)(b - a);
  return (fclose(f) == 0 && ok) ? 0 : -1;
}

/* Media tile that opens the local web page (same method as ftpsrv) */
static int install_tile(void) {
  struct stat st;
  if (!stat(DATA "/beamng_manager.installed", &st) &&
      !stat("/user/app/" TITLE "/sce_sys/param.json", &st)) return 0;
  int (*by_dir)(const char *, const char *, void *) = 0;
  uint32_t h;
  int err = sceAppInstUtilInitialize();
  if (err) return err;
  mkdir("/user/app/" TITLE, 0755);
  mkdir("/user/app/" TITLE "/sce_sys", 0755);
  if (put_file("/user/app/" TITLE "/sce_sys/icon0.png", icon, icon_end) ||
      put_file("/user/app/" TITLE "/sce_sys/param.json", param, param_end)) return -1;
  if (!kernel_dynlib_handle(-1, "libSceAppInstUtil.sprx", &h))
    by_dir = (void *)kernel_dynlib_resolve(-1, h, "Wudg3Xe3heE");
  err = by_dir ? by_dir(TITLE, "/user/app/", 0) : sceAppInstUtilAppInstallAll(0);
  if (!err) put_file(DATA "/beamng_manager.installed", param, param_end);
  return err;
}
#else
static void notify(const char *s) { puts(s); }
static int install_tile(void) { return 0; }
#endif

static void send_all(int fd, const char *p, size_t n) {
  while (n) {
    ssize_t w = send(fd, p, n, 0);
    if (w <= 0) return;
    p += w; n -= w;
  }
}

static void reply(int fd, const char *status, const char *type, const char *body, size_t n) {
  char h[256];
  int l = snprintf(h, sizeof h, "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\n"
                   "Cache-Control: no-store\r\nConnection: close\r\n\r\n", status, type, n);
  send_all(fd, h, l);
  send_all(fd, body, n);
}
static void text(int fd, const char *status, const char *s) {
  reply(fd, status, "text/plain; charset=utf-8", s, strlen(s));
}

static void list(int fd) {
  size_t cap = 1 << 18, n = 0;
  char *out = malloc(cap);
  if (!out) return;
  out[n++] = '[';
  for (int on = 1; on >= 0; on--)
    for (int a = 0; a < 3; a++) {
      char dir[512], path[1024];
      snprintf(dir, sizeof dir, "%s/%s", on ? ON : OFF, AREAS[a]);
      DIR *d = opendir(dir);
      if (!d) continue;
      struct dirent *e;
      while ((e = readdir(d))) {
        size_t len = strlen(e->d_name);
        struct stat st;
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        if (e->d_name[0] == '.' || stat(path, &st)) continue;
        if (a == 2 ? !S_ISDIR(st.st_mode)
                   : (!S_ISREG(st.st_mode) || len < 4 || strcasecmp(e->d_name + len - 4, ".zip"))) continue;
        if (n + 2048 > cap) break;
        n += sprintf(out + n, "%s{\"on\":%d,\"area\":%d,\"size\":%lld,\"name\":\"",
                     n > 1 ? "," : "", on, a, a == 2 ? -1LL : (long long)st.st_size);
        for (unsigned char *c = (unsigned char *)e->d_name; *c; c++) {
          if (*c == '"' || *c == '\\') out[n++] = '\\';
          if (*c >= 32) out[n++] = *c;
        }
        n += sprintf(out + n, "\"}");
      }
      closedir(d);
    }
  out[n++] = ']';
  reply(fd, "200 OK", "application/json", out, n);
  free(out);
}

static int hexv(int c) {
  if (c >= '0' && c <= '9') return c - '0';
  c |= 32;
  return (c >= 'a' && c
