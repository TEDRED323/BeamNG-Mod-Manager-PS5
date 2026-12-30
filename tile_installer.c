#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <ps5/kernel.h>

#define TITLE_ID "BMGR00002"
#define APP_DIR "/user/app/" TITLE_ID

#define ASSET(name, file) \
  __asm__(".section .rodata\\n.balign 16\\n.global " #name "\\n" #name ":\\n" \
          ".incbin \\"" file "\\"\\n.global " #name "_end\\n" #name "_end:\\n.text\\n"); \
  extern const uint8_t name[]; \
  extern const uint8_t name##_end[]

ASSET(param_json, "param.json");
ASSET(icon_png, "icon0.png");

int sceAppInstUtilInitialize(void);
int sceAppInstUtilTerminate(void);
int sceAppInstUtilAppInstallAll(void *);

int sceKernelSendNotificationRequest(int, void *, size_t, int);

static void notify(const char *message) {
  struct { char reserved[45]; char text[3075]; } req = {0};
  snprintf(req.text, sizeof(req.text), "%s", message);
  sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
}

static int make_dir(const char *path) {
  if (mkdir(path, 0755) == 0 || errno == EEXIST) return 0;
  char message[192];
  snprintf(message, sizeof(message), "BMGR TILE: mkdir failed (%s), errno=%d", path, errno);
  notify(message);
  return -1;
}

static int write_file(const char *path, const uint8_t *data, size_t size) {
  FILE *file = fopen(path, "wb");
  if (!file) return -1;
  int ok = fwrite(data, 1, size, file) == size;
  if (fclose(file)) ok = 0;
  return ok ? 0 : -1;
}

int main(void) {
  int (*install_title_dir)(const char *, const char *, void *) = 0;
  pid_t pid = getpid();
  intptr_t rootvnode = kernel_get_root_vnode();
  uint32_t handle = 0;
  int err;

  setvbuf(stdout, NULL, _IONBF, 0);
  notify("BMGR TILE INSTALLER: started");

  /* This payload runs alone: elevate and leave the payload sandbox first. */
  if (rootvnode) {
    kernel_set_proc_rootdir(pid, rootvnode);
    kernel_set_proc_jaildir(pid, 0);
  }
  kernel_set_ucred_uid(pid, 0);
  kernel_set_ucred_ruid(pid, 0);
  kernel_set_ucred_svuid(pid, 0);
  kernel_set_ucred_rgid(pid, 0);
  kernel_set_ucred_svgid(pid, 0);
  notify("BMGR TILE: credentials elevated");

  err = sceAppInstUtilInitialize();
  if (err) {
    char message[128];
    snprintf(message, sizeof(message), "BMGR TILE: initialize error 0x%08X", err);
    notify(message);
    return 1;
  }

  if (make_dir("/user/app") || make_dir(APP_DIR) || make_dir(APP_DIR "/sce_sys")) {
    sceAppInstUtilTerminate();
    return 1;
  }

  if (write_file(APP_DIR "/sce_sys/param.json", param_json,
                 (size_t)(param_json_end - param_json)) ||
      write_file(APP_DIR "/sce_sys/icon0.png", icon_png,
                 (size_t)(icon_png_end - icon_png))) {
    notify("BMGR TILE: writing param.json/icon0.png failed");
    sceAppInstUtilTerminate();
    return 1;
  }
  notify("BMGR TILE: files written");

  if (!kernel_dynlib_handle(-1, "libSceAppInstUtil.sprx", &handle))
    install_title_dir = (void *)kernel_dynlib_resolve(-1, handle, "Wudg3Xe3heE");

  notify("BMGR TILE: registering title");
  if (install_title_dir)
    err = install_title_dir(TITLE_ID, "/user/app/", NULL);
  else {
    notify("BMGR TILE: TitleDir unavailable, trying AppInstallAll");
    err = sceAppInstUtilAppInstallAll(NULL);
  }
  sceAppInstUtilTerminate();

  if (err) {
    char message[128];
    snprintf(message, sizeof(message), "BMGR TILE: registration error 0x%08X", err);
    notify(message);
    return 1;
  }

  notify("BMGR TILE: registration API returned success");
  notify("BMGR TILE INSTALLER: finished; check Media tab");
  return 0;
}
