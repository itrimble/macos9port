#include "simpletext.h"
#include "notes.h"
#include "session_int.h"
#include "volume_directory.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

/* Plain-text SimpleText stand-in: create a new numbered document in Documents
 * and open it in the notes editor. Styled runs and inline images are not
 * implemented; the menu title says SimpleText, the editor is plain text. */

int simpletext_command(Session *s, int cmd) {
    if (cmd != CMD_SIMPLE_TEXT || !s) return 0;
    int dir = volume_directory_open(s->root, "Documents");
    if (dir < 0) { dialog_info(s, "SimpleText", "The Documents folder is unavailable."); return 1; }
    char name[64], rel[OSPI_PATH];
    for (int i = 1; i < 1000; i++) {
        snprintf(name, sizeof name, "Untitled %d.txt", i);
        int fd = openat(dir, name, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
        if (fd >= 0) {
            close(fd);
            snprintf(rel, sizeof rel, "Documents/%s", name);
            close(dir);
            if (notes_open_document(s, "Untitled", rel) != 0)
                dialog_info(s, "SimpleText", "The new document could not be opened.");
            return 1;
        }
        if (errno != EEXIST) break;
    }
    close(dir);
    dialog_info(s, "SimpleText", "A new document could not be created.");
    return 1;
}
