#include "script_editor.h"
#include "notes.h"
#include "osa_session.h"
#include "session_int.h"
#include "volume_directory.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define SCRIPT_REL "Documents/Script Editor.txt"
static const char sample[] =
    "-- OS999 Script Editor\n"
    "-- get name | get version | get theme\n"
    "-- set theme to \"Platinum\"\n"
    "get version\n";

static int ensure_script(Session *s) {
    int dir = volume_directory_open(s->root, "Documents");
    if (dir < 0) return -1;
    int fd = openat(dir, "Script Editor.txt", O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
    if (fd >= 0) {
        size_t off = 0;
        while (off < sizeof sample - 1) {
            ssize_t n = write(fd, sample + off, sizeof sample - 1 - off);
            if (n <= 0) { close(fd); close(dir); return -1; }
            off += (size_t)n;
        }
        close(fd); close(dir);
        return 0;
    }
    int saved = errno;
    close(dir);
    if (saved != EEXIST) return -1;
    dir = volume_directory_open(s->root, "Documents");
    if (dir < 0) return -1;
    struct stat st;
    int ok = fstatat(dir, "Script Editor.txt", &st, AT_SYMLINK_NOFOLLOW) == 0 &&
             S_ISREG(st.st_mode) && st.st_nlink == 1;
    close(dir);
    return ok ? 0 : -1;
}

int script_editor_command(Session *s, int cmd) {
    if (!s || (cmd != CMD_SCRIPT_EDITOR && cmd != CMD_SCRIPT_RUN)) return 0;
    for (int i = 0; i < s->nwin; i++)
        if (s->win[i].kind == WIN_TEXT && !strcmp(s->win[i].rel, SCRIPT_REL)) {
            if (cmd == CMD_SCRIPT_RUN) {
                char out[OSPI_NAME], err[192];
                int rc = osa_session_run_source(s, window_text(&s->win[i]), out, sizeof out, err, sizeof err);
                dialog_info(s, rc ? "Script Error" : "Script Result", rc ? err : out);
            } else bring_front(s, i);
            return 1;
        }
    if (cmd == CMD_SCRIPT_RUN) return 1;   /* no editor yet: nothing to run */
    if (ensure_script(s) != 0 || notes_open_document(s, "Script Editor", SCRIPT_REL) != 0)
        dialog_info(s, "Script Editor", "The script document could not be created or opened.");
    return 1;
}
