// Headless 1-click PS4 Linux loader (no GPU/VideoOut init).
// Reads /data/payloads/Linux-EndeavourOS-1GB.bin if present, otherwise uses
// the bundled /app0/assets/payload.bin, sends it cleanly to GoldHEN BinLoader
// on 127.0.0.1:9090 with a blocking send loop, and notifies on any error.

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <orbis/Sysmodule.h>
#include <orbis/SystemService.h>
#include <orbis/libkernel.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#define PRIMARY_PAYLOAD_PATH "/data/payloads/Linux-EndeavourOS-1GB.bin"
#define BUNDLED_PAYLOAD_PATH "/app0/assets/payload.bin"
#define BINLOADER_IP "127.0.0.1"
#define BINLOADER_PORT 9090
#define MAX_PAYLOAD_SIZE (4 * 1024 * 1024)

_Static_assert(sizeof(OrbisNotificationRequest) == 3120,
               "OrbisNotificationRequest size mismatch");

static void notify(const char *msg) {
  OrbisNotificationRequest req;
  memset(&req, 0, sizeof(req));
  req.type = NotificationRequest;
  req.targetId = -1;
  req.useIconImageUri = 1;
  snprintf(req.iconUri, sizeof(req.iconUri), "%s",
           "cxml://psnotification/tex_icon_system");
  snprintf(req.message, sizeof(req.message), "%s", msg);
  sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
}

static uint8_t *read_file_all(const char *path, size_t *out_size) {
  FILE *fp = fopen(path, "rb");
  if (!fp) {
    return NULL;
  }

  if (fseek(fp, 0, SEEK_END) != 0) {
    fclose(fp);
    return NULL;
  }
  long pos = ftell(fp);
  if (pos <= 0 || (size_t)pos > MAX_PAYLOAD_SIZE) {
    fclose(fp);
    return NULL;
  }
  if (fseek(fp, 0, SEEK_SET) != 0) {
    fclose(fp);
    return NULL;
  }

  size_t size = (size_t)pos;
  uint8_t *buf = (uint8_t *)malloc(size);
  if (!buf) {
    fclose(fp);
    return NULL;
  }

  size_t nread = fread(buf, 1, size, fp);
  fclose(fp);
  if (nread != size) {
    free(buf);
    return NULL;
  }

  *out_size = size;
  return buf;
}

static int send_to_binloader(const uint8_t *buf, size_t size, int *out_errno) {
  int fd = socket(AF_INET, SOCK_STREAM, 0);
  if (fd < 0) {
    *out_errno = errno;
    return -1;
  }

  struct timeval tv;
  tv.tv_sec = 5;
  tv.tv_usec = 0;
  setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));

  struct sockaddr_in addr;
  memset(&addr, 0, sizeof(addr));
  addr.sin_family = AF_INET;
  addr.sin_port = htons(BINLOADER_PORT);
  addr.sin_addr.s_addr = inet_addr(BINLOADER_IP);

  if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
    *out_errno = errno;
    close(fd);
    return -1;
  }

  int flags = 0;
#ifdef MSG_NOSIGNAL
  flags |= MSG_NOSIGNAL;
#endif

  size_t sent_total = 0;
  while (sent_total < size) {
    ssize_t n = send(fd, buf + sent_total, size - sent_total, flags);
    if (n < 0) {
      if (errno == EINTR) {
        continue;
      }
      *out_errno = errno;
      close(fd);
      return -2;
    }
    if (n == 0) {
      *out_errno = EPIPE;
      close(fd);
      return -2;
    }
    sent_total += (size_t)n;
  }

  shutdown(fd, SHUT_WR);
  close(fd);
  return 0;
}

static void exit_app(void) {
  sceSystemServiceLoadExec("exit", NULL);
}

int main(void) {
  sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SYSTEM_SERVICE);

  size_t payload_size = 0;
  const char *used_path = PRIMARY_PAYLOAD_PATH;
  uint8_t *payload = read_file_all(PRIMARY_PAYLOAD_PATH, &payload_size);
  if (!payload) {
    used_path = BUNDLED_PAYLOAD_PATH;
    payload = read_file_all(BUNDLED_PAYLOAD_PATH, &payload_size);
  }

  if (!payload) {
    notify("Boot Linux: payload file not found!");
    sceKernelSleep(1);
    exit_app();
    return 1;
  }

  (void)used_path;
  int err = 0;
  int rc = send_to_binloader(payload, payload_size, &err);
  free(payload);

  if (rc == -1) {
    notify("Enable GoldHEN -> Settings -> BinLoader Server (port 9090)");
    sceKernelSleep(2);
    exit_app();
    return 1;
  }
  if (rc == -2) {
    char msg[128];
    snprintf(msg, sizeof(msg), "Boot Linux: send failed (errno %d)", err);
    notify(msg);
    sceKernelSleep(2);
    exit_app();
    return 1;
  }

  notify("Booting EndeavourOS Linux...");
  // Give BinLoader a moment to hand off without racing app teardown.
  sceKernelSleep(3);
  exit_app();
  return 0;
}
