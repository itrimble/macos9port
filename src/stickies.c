#include "stickies.h"
#include "notes.h"
#include "session_int.h"
#include "volume_directory.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define STICKY_REL "Documents/Stickies.txt"

static int ensure_sticky(Session *s) {
    int dir = volume_directory_open(s->root, "Documents");
    if (dir < 0) return -1;
    int fd = openat(dir, "Stickies.txt", O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
    if (fd >= 0) { close(fd); close(dir); return 0; }
    int saved = errno;
    close(dir);
    if (saved != EEXIST) return -1;
    struct stat st;
    dir = volume_directory_open(s->root, "Documents");
    if (dir < 0) return -1;
    int ok = fstatat(dir, "Stickies.txt", &st, AT_SYMLINK_NOFOLLOW) == 0 && S_ISREG(st.st_mode) && st.st_nlink == 1;
    close(dir);
    return ok ? 0 : -1;
}

int stickies_command(Session *s, int cmd) {
    if (cmd != CMD_STICKIES || !s) return 0;
    for (int i = 0; i < s->nwin; i++) {
        if (s->win[i].kind == WIN_TEXT && !strcmp(s->win[i].rel, STICKY_REL)) {
            bring_front(s, i);
            return 1;
        }
    }
    if (ensure_sticky(s) != 0) {
        dialog_info(s, "Stickies", "The Stickies note could not be created or read.");
        return 1;
    }
    if (notes_open_document(s, "Stickies", STICKY_REL) != 0)
        dialog_info(s, "Stickies", "The Stickies note could not be opened.");
    return 1;
}
