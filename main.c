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
#define TITLE "BMGR00002"
#ifndef DATA
#define DATA "/data"
#endif
#define ROOT DATA "/beamng"
#define ON ROOT "/mods"
#define OFF ROOT "/disabled"
#define LOG ROOT "/log.txt"

#define ASSET(n, f) __asm__(".section .rodata\n.global " #n "\n.global " #n "_end\n" \
  #n ":\n.incbin \"" f "\"\n" #n "_end:\n.previous\n"); extern const char n[], n##_end[]
ASSET(page, "page.html");

static const char *AREAS[] = {"", "repo", "unpacked"};

#ifdef __PROSPERO__
#include <ps5/kernel.h>
ASSET(icon, "icon0.png");
ASSET(param, "param.json");
int sceKernelSendNotificationRequest(int, void *, size_t, int);

static void notify(const char *s) {
  struct { char pad[45]; char msg[3075]; } r = {0};
  snprintf(r.msg, sizeof r.msg, "%s", s);
  sceKernelSendNotificationRequest(0, &r, sizeof r, 0);
  FILE *f = fopen(LOG, "a");
  if (f) { fprintf(f, "%s\n", s); fclose(f); }
}

#ifndef BMGR_NO_TILE
#include <errno.h>
int sceAppInstUtilInitialize(void);
int sceAppInstUtilTerminate(void);
int sceAppInstUtilAppInstallAll(void *);

static int put_file(const char *p, const char *a, const char *b) {
  FILE *f = fopen(p, "wb");
  if (!f) return -1;
  size_t size = (size_t)(b - a);
  int ok = fwrite(a, 1, size, f) == size;
  if (fclose(f)) ok = 0;
  return ok ? 0 : -1;
}

static int make_dir(const char *p) {
  return mkdir(p, 0755) == 0 || errno == EEXIST ? 0 : -1;
}

/* Register the Media tile using the same TitleDir flow as Payload Manager. */
static int install_tile(void) {
  struct stat st;
  /* /user/app is outside the payload sandbox and requires root credentials. */
  pid_t pid = getpid();
  intptr_t rootvnode = kernel_get_root_vnode();
  if (rootvnode) {
    kernel_set_proc_rootdir(pid, rootvnode);
    kernel_set_proc_jaildir(pid, 0);
  }
  kernel_set_ucred_uid(pid, 0);
  kernel_set_ucred_ruid(pid, 0);
  kernel_set_ucred_svuid(pid, 0);
  kernel_set_ucred_rgid(pid, 0);
  kernel_set_ucred_svgid(pid, 0);
  if (!stat(ROOT "/tile.ok", &st) &&
      !stat("/user/app/" TITLE "/sce_sys/param.json", &st) &&
      !stat("/user/app/" TITLE "/sce_sys/icon0.png", &st)) {
    notify("BeamNG плитка: уже зарегистрирована");
    return 0;
  }

  notify("BeamNG TILE: initialize");
  int err = sceAppInstUtilInitialize();
  if (err) {
    char m[128];
    snprintf(m, sizeof m, "BeamNG TILE: initialize error 0x%08X", err);
    notify(m);
    return err;
  }

  if (make_dir("/user/app") ||
      make_dir("/user/app/" TITLE) ||
      make_dir("/user/app/" TITLE "/sce_sys")) {
    notify("BeamNG TILE: не удалось создать папки");
    sceAppInstUtilTerminate();
    return -1;
  }

  notify("BeamNG TILE: writing icon and param");
  if (put_file("/user/app/" TITLE "/sce_sys/icon0.png", icon, icon_end) ||
      put_file("/user/app/" TITLE "/sce_sys/param.json", param, param_end)) {
    notify("BeamNG TILE: ошибка записи файлов");
    sceAppInstUtilTerminate();
    return -1;
  }

  int (*install_dir)(const char *, const char *, void *) = 0;
  uint32_t handle = 0;
  if (!kernel_dynlib_handle(-1, "libSceAppInstUtil.sprx", &handle))
    install_dir = (void *)kernel_dynlib_resolve(-1, handle, "Wudg3Xe3heE");

  notify("BeamNG TILE: registering");
  err = install_dir ? install_dir(TITLE, "/user/app/", 0)
                    : sceAppInstUtilAppInstallAll(0);
  sceAppInstUtilTerminate();

  if (!err) {
    put_file(ROOT "/tile.ok", param, param_end);
    notify(install_dir ? "BeamNG TILE: TitleDir success" :
                         "BeamNG TILE: InstallAll success");
  } else {
    char m[128];
    snprintf(m, sizeof m, "BeamNG TILE: registration error 0x%08X", err);
    notify(m);
  }
  return err;
}
#else
static int install_tile(void) { notify("BMGR NO-TILE: tile disabled"); return 0; }
#endif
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
  return (c >= 'a' && c <= 'f') ? c - 'a' + 10 : -1;
}

static int remove_tree(const char *p) {
  struct stat st;
  if (lstat(p, &st)) return -1;
  if (!S_ISDIR(st.st_mode)) return unlink(p);
  DIR *d = opendir(p);
  if (!d) return -1;
  struct dirent *e;
  while ((e = readdir(d))) {
    char c[2048];
    if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
    if (snprintf(c, sizeof c, "%s/%s", p, e->d_name) < (int)sizeof c) remove_tree(c);
  }
  closedir(d);
  return rmdir(p);
}

static void upload(int fd, const char *name, long long len, const char *early, size_t have) {
  char tmp[600], dst[600], buf[65536];
  size_t l = strlen(name);
  struct stat st;
  if (len <= 0 || l < 5 || strcasecmp(name + l - 4, ".zip")) { text(fd, "400 Bad Request", "Нужен файл .zip"); return; }
  snprintf(dst, sizeof dst, "%s/%s", ON, name);
  if (!stat(dst, &st)) { text(fd, "409 Conflict", "Такой мод уже есть. Сначала удалите старый."); return; }
  snprintf(tmp, sizeof tmp, "%s/.upload-%d", ON, fd);
  FILE *f = fopen(tmp, "wb");
  if (!f) { text(fd, "500 Error", "Не удалось создать файл"); return; }
  if ((long long)have > len) have = len;
  int ok = fwrite(early, 1, have, f) == have;
  long long left = len - have;
  while (ok && left > 0) {
    ssize_t r = recv(fd, buf, left < (long long)sizeof buf ? (size_t)left : sizeof buf, 0);
    if (r <= 0) break;
    ok = fwrite(buf, 1, r, f) == (size_t)r;
    left -= r;
  }
  if (fclose(f)) ok = 0;
  if (ok && !left && !rename(tmp, dst)) { chmod(dst, 0777); text(fd, "200 OK", "ok"); }
  else { unlink(tmp); text(fd, "500 Error", "Загрузка не удалась (проверьте место на диске)"); }
}

/* reports the result of the tile install */
static void *tile_thread(void *arg) {
  char m[120];
  int err = install_tile();
  if (err) snprintf(m, sizeof m, "BeamNG менеджер: плитка не установилась, ошибка 0x%08X", err);
  else snprintf(m, sizeof m, "BeamNG менеджер: плитка готова");
  notify(m);
  return arg;
}

static void *serve(void *arg) {
  int fd = (int)(intptr_t)arg;
  char req[8192], method[8], url[2048], name[256] = "", path[600], to[600];
  size_t n = 0;
  char *body = NULL;
  while (n < sizeof req - 1) {
    ssize_t r = recv(fd, req + n, sizeof req - 1 - n, 0);
    if (r <= 0) goto done;
    n += r; req[n] = 0;
    if ((body = strstr(req, "\r\n\r\n"))) break;
  }
  if (!body || sscanf(req, "%7s %2047s", method, url) != 2) goto done;
  body += 4;
  if (!strcmp(url, "/")) { reply(fd, "200 OK", "text/html; charset=utf-8", page, page_end - page); goto done; }
  if (!strcmp(url, "/api/mods")) { list(fd); goto done; }

  long long len = 0;
  int ours = 0;
  for (char *h = strstr(req, "\r\n"); h && h + 2 < body; h = strstr(h + 2, "\r\n")) {
    if (!strncasecmp(h + 2, "Content-Length:", 15)) len = atoll(h + 17);
    if (!strncasecmp(h + 2, "X-Mods:", 7)) ours = 1;
  }
  /* other web sites cannot set this header, so they cannot touch the mods */
  if (strcmp(method, "POST") || !ours) { text(fd, "403 Forbidden", "forbidden"); goto done; }

  char *q = strstr(url, "name="), *a = strstr(url, "area="), *o = strstr(url, "on=");
  if (!q) goto bad;
  size_t k = 0;
  for (q += 5; *q && *q != '&' && k < sizeof name - 1; q++) {
    if (*q == '%' && hexv(q[1]) >= 0 && hexv(q[2]) >= 0) { name[k++] = hexv(q[1]) * 16 + hexv(q[2]); q += 2; }
    else name[k++] = *q;
  }
  name[k] = 0;
  if (!name[0] || name[0] == '.' || strchr(name, '/')) goto bad;
  if (!strncmp(url, "/api/upload?", 12)) { upload(fd, name, len, body, n - (body - req)); goto done; }

  int area = a ? a[5] - '0' : -1, on = o ? o[3] == '1' : -1;
  if (area < 0 || area > 2 || on < 0) goto bad;
  snprintf(path, sizeof path, "%s/%s/%s", on ? ON : OFF, AREAS[area], name);
  snprintf(to, sizeof to, "%s/%s/%s", on ? OFF : ON, AREAS[area], name);
  int err = -1;
  struct stat st;
  if (!strncmp(url, "/api/toggle?", 12)) err = !stat(to, &st) ? -1 : rename(path, to);
  else if (!strncmp(url, "/api/delete?", 12)) err = remove_tree(path);
  text(fd, err ? "500 Error" : "200 OK", err ? "Не получилось. Обновите список." : "ok");
  goto done;
bad:
  text(fd, "400 Bad Request", "Неверный запрос");
done:
  close(fd);
  return NULL;
}

#ifdef __PROSPERO__
/* mounting logic, same as the old beamng_mods.elf */
#include <errno.h>
#include <sys/types.h>
#include <sys/param.h>
#include <sys/event.h>
#include <sys/mount.h>
#include <sys/sysctl.h>
#include <sys/uio.h>

int sceKernelGetAppInfo(int, void *);

static int find_game(void) {
  int mib[4] = {1, 14, 8, 0}, titled = -1, eboot = -1;
  size_t len = 0;
  if (sysctl(mib, 4, 0, &len, 0, 0)) return -1;
  len += 0x4400;
  char *buf = malloc(len);
  if (!buf) return -1;
  if (!sysctl(mib, 4, buf, &len, 0, 0))
    for (char *p = buf; p < buf + len; p += *(int *)p) {
      if (*(int *)p <= 0) break;
      int pid = *(int *)(p + 0x48);
      if (p[0x184] == 5 || pid <= 0) continue; /* zombie */
      char info[96] = {0};
      if (sceKernelGetAppInfo(pid, info)) memset(info, 0, sizeof info);
      if (!memcmp(info + 20, "PPSA30451", 9)) titled = pid;
      if (!strcmp(p + 0x1bf, "eboot.bin")) eboot = pid;
    }
  free(buf);
  return titled > 0 ? titled : eboot;
}

/* index of the game sandbox, or -1 */
static int find_sandbox(void) {
  char p[256];
  struct stat st;
  for (int i = 0; i < 16; i++) {
    snprintf(p, sizeof p, "/mnt/sandbox/PPSA30451_%03d/temp0/BeamNG/BeamNG.drive.ini", i);
    if (!stat(p, &st)) return i;
  }
  return -1;
}

static int mount_mods(char *to) {
  struct iovec v[6] = {
    {"fstype", 7}, {"nullfs", 7}, {"from", 5}, {ON, sizeof ON}, {"fspath", 7}, {to, strlen(to) + 1}};
  return nmount(v, 6, 0);
}

static void wait_exit(int pid) {
  struct kevent ev;
  struct timespec ts = {0, 100000000};
  int kq = kqueue(), watching = 0;
  if (kq >= 0) {
    EV_SET(&ev, pid, EVFILT_PROC, EV_ADD, NOTE_EXIT, 0, 0);
    watching = !kevent(kq, &ev, 1, 0, 0, 0);
  }
  for (;;) {
    if (watching) { if (kevent(kq, 0, 0, &ev, 1, &ts) > 0) break; }
    else if (find_game() != pid) break;
    else usleep(100000);
  }
  if (kq >= 0) close(kq);
}

static void unmount_mods(const char *to) {
  struct statfs fs;
  for (int i = 0; i < 50; i++) {
    if (statfs(to, &fs) || strcmp(fs.f_fstypename, "nullfs") || strcmp(fs.f_mntonname, to)) return;
    if (!unmount(to, 0)) return;
    usleep(100000);
  }
  if (unmount(to, MNT_FORCE)) notify("BeamNG: не удалось отключить папку модов, перезагрузите PS5");
}

static void watch_game(void) {
  /* Do not wait for the sandbox before checking the process: the sandbox
     directory can survive after the game exits. */
  if (find_game() > 0) {
    notify("BeamNG: сначала закройте игру, я подожду");
    while (find_game() > 0) usleep(500000);
  }
  notify("BeamNG: готово, запускайте игру");

  for (;;) {
    int pid = find_game();
    if (pid <= 0) {
      usleep(100000);
      continue;
    }

    /* The game process can appear a little before its sandbox files. */
    int box = -1;
    for (int i = 0; i < 100 && find_game() == pid; i++) {
      box = find_sandbox();
      if (box >= 0) break;
      usleep(100000);
    }
    if (find_game() != pid) continue;
    if (box < 0) {
      notify("BeamNG: не найдена папка игры");
      wait_exit(pid);
      continue;
    }

    static const char *parts[] = {"BeamNG", "BeamNG.drive", "current", "mods"};
    char to[256];
    int n = snprintf(to, sizeof to, "/mnt/sandbox/PPSA30451_%03d/temp0", box);
    int i;
    if (n < 0 || (size_t)n >= sizeof to) {
      notify("BeamNG: неверный путь к папке модов");
      wait_exit(pid);
      continue;
    }
    for (i = 0; i < 4; i++) {
      int added = snprintf(to + n, sizeof to - (size_t)n, "/%s", parts[i]);
      if (added < 0 || (size_t)added >= sizeof to - (size_t)n) break;
      n += added;
      if (mkdir(to, 0777) && errno != EEXIST) break;
    }

    int mounted = i == 4 && !mount_mods(to);
    notify(mounted ? "BeamNG: папка модов подключена" :
                     "BeamNG: не удалось подключить папку модов");
    wait_exit(pid);
    if (mounted) unmount_mods(to);
  }
}
#else
static void watch_game(void) { for (;;) pause(); }
#endif

static void *web_thread(void *arg) {
  int s = (int)(intptr_t)arg;
  for (;;) {
    int c = accept(s, 0, 0);
    if (c < 0) { usleep(200000); continue; }
    struct timeval tv = {60, 0};
    setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
    pthread_t t;
    if (pthread_create(&t, 0, serve, (void *)(intptr_t)c)) close(c);
    else pthread_detach(t);
  }
}

int main(void) {
  /* First observable action: distinguish loader/entry failures from later init failures. */
  notify("BMGR BUILD 13: main entry reached");
  signal(SIGPIPE, SIG_IGN);
  umask(0);
  mkdir(ROOT, 0777);
  unlink(LOG);
  notify("BMGR BUILD 12 / PS5 SDK 14.42: main() запущен");

  int s = socket(AF_INET, SOCK_STREAM, 0), yes = 1;
  if (s < 0) {
    notify("BMGR BUILD 12: socket() завершился ошибкой");
    return 1;
  }
  setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
  struct sockaddr_in sa = {0};
  sa.sin_family = AF_INET;
  sa.sin_port = htons(PORT);
  if (bind(s, (void *)&sa, sizeof sa)) {
    char m[160];
    snprintf(m, sizeof m, "BMGR BUILD 12: bind(8642) ошибка %d", errno);
    notify(m);
    close(s);
    return 1;
  }
  if (listen(s, 8)) {
    char m[160];
    snprintf(m, sizeof m, "BMGR BUILD 12: listen() ошибка %d", errno);
    notify(m);
    close(s);
    return 1;
  }
  notify("BMGR BUILD 12: HTTP socket слушает порт 8642");
  /* move data of the old two payloads into one folder and remove their leftovers */
  rename(DATA "/beamng_mods", ON);
  rename(DATA "/beamng_mods_off", OFF);
  mkdir(ON, 0777); mkdir(OFF, 0777);
  for (int a = 1; a < 3; a++) {
    char p[512];
    snprintf(p, sizeof p, "%s/%s", OFF, AREAS[a]); mkdir(p, 0777);
  }
  const char *old[] = {"beamng_mods.log", "beamng_mods.lock", "beamng_mods.stop",
                       "beamng_manager.log", "beamng_manager.installed"};
  for (int j = 0; j < 5; j++) {
    char p[256];
    snprintf(p, sizeof p, "%s/%s", DATA, old[j]);
    unlink(p);
  }
  char ip[INET_ADDRSTRLEN] = "IP-PS5", msg[200];
  struct ifaddrs *ifs, *i;
  if (!getifaddrs(&ifs)) {
    for (i = ifs; i; i = i->ifa_next)
      if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && strncmp(i->ifa_name, "lo", 2))
        inet_ntop(AF_INET, &((struct sockaddr_in *)i->ifa_addr)->sin_addr, ip, sizeof ip);
    freeifaddrs(ifs);
  }
  snprintf(msg, sizeof msg, "BeamNG менеджер модов: http://%s:%d", ip, PORT);
  notify(msg);

  pthread_t web;
  int thread_err = pthread_create(&web, 0, web_thread, (void *)(intptr_t)s);
  if (thread_err) {
    char m[160];
    snprintf(m, sizeof m, "BMGR BUILD 12: web thread ошибка %d", thread_err);
    notify(m);
    close(s);
    return 1;
  }
  notify("BMGR BUILD 12: web thread запущен");
  tile_thread(0);
  watch_game();
  return 0;
}
