#pragma once

// Loads the Orbis OpenJDK runtime PRX and invokes main_class.main(argv).
// jvm_opts are passed to JNI_CreateJavaVM (the runner adds java.home/tmpdir/
// user.home itself). Returns 0 if main() returned normally; -1 otherwise.
int jvm_run(const char *jre_dir, const char *cwd, const char *tmp_dir,
            const char *main_class,
            const char *const *jvm_opts, int n_jvm_opts,
            char *const *argv, int argc, char *err, int err_sz);
