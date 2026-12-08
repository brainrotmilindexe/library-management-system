/*
 * idbfs_glue.js  --  Emscripten JS library glue.
 *
 * The C program writes its .dat files to /data.  This hook links the
 * IDBFS backend into the WebAssembly module (so the directory is backed
 * by IndexedDB and survives reloads) and mounts it at the given path.
 * It is called once by public/api.js before the C API is used.
 */
addToLibrary({
  lib_mount_idbfs__deps: ['$IDBFS'],
  lib_mount_idbfs: (pathPtr) => {
    const path = UTF8ToString(pathPtr);
    try {
      FS.mkdir(path);
    } catch (err) {
      /* Directory already exists: nothing to do. */
    }
    FS.mount(IDBFS, {}, path);
    Module['IDBFS'] = IDBFS;
  }
});
