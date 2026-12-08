/*
 * seed_data.c  --  Creates the empty data/*.dat files in the repository.
 *
 * These files are only a template: at runtime the C program keeps its
 * data in the browser filesystem (/data), not in this folder.  Run with
 * `make seed` to regenerate them.
 */

#include "library.h"

#include <stdio.h>

int main(void)
{
    Settings settings;

    if (lib_init_files() != LIB_OK) {
        fprintf(stderr, "Could not create data files: %s\n", lib_last_error());
        return 1;
    }
    if (settings_load(&settings) != LIB_OK) {
        fprintf(stderr, "Could not create settings: %s\n", lib_last_error());
        return 1;
    }
    printf("Created empty record files in %s\n", LIB_DATA_DIR);
    return 0;
}
