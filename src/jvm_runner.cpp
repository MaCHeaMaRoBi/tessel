// Minimal Orbis OpenJDK runner: loads lib/server/libjvm.prx and calls a Java main.
#include "jvm_runner.h"
#include "log.h"
#include "relaunch.h"
#include "tessel_exit_hook_class.h"

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <fcntl.h>
#include <string>
#include <sys/stat.h>
#include <vector>

#include <jni.h>
#include <orbis/SystemService.h>
#include <orbis/libkernel.h>
#include <time.h>
#include <unistd.h>

typedef int (*ConfigureFn)(const char *, const char *, const char *);
typedef int (*SetLogFn)(const char *);
typedef int (*InitFn)(void);
typedef jint (JNICALL *CreateVMFn)(JavaVM **, void **, void *);
typedef jint (JNICALL *DefaultArgsFn)(void *);

static void *sym(int32_t mod, const char *name) {
    void *p = NULL;
    if (sceKernelDlsym(mod, name, &p) < 0) return NULL;
    return p;
}

static double mono_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1000000.0;
}

// Some Minecraft versions (1.16.5) call System.exit(0) from Minecraft.stop()
// instead of returning from main(), so jvm_run never gets control back and
// the PS4 process would exit to the home menu. A JVM shutdown hook re-enters
// the launcher here while Shutdown.halt is still blocked waiting for hooks;
// sceSystemServiceLoadExec("/app0/eboot.bin") then replaces the image with a
// fresh Tessel process. Other shutdown hooks get a short window to finish.
static void JNICALL tessel_exit_hook_run(JNIEnv *env, jobject self) {
    (void)env;
    (void)self;
    for (int i = 0; i < 20; i++) sceKernelUsleep(10000);
    for (int attempt = 1; attempt <= TESSEL_RELAUNCH_MAX_ATTEMPTS; attempt++) {
        if (attempt > 1) sceKernelUsleep(60000);
        logf("app: JVM exit requested; relaunching launcher via %s (attempt %d/%d)",
             tessel_relaunch_path(), attempt, TESSEL_RELAUNCH_MAX_ATTEMPTS);
        int rc = sceSystemServiceLoadExec(tessel_relaunch_path(), NULL);
        logf("app: SceSystemServiceLoadExec relaunch from JVM exit rc=%d", rc);
        if (rc == 0) {
            for (int i = 0; i < 10; i++) sceKernelUsleep(10000);
        }
    }
    logf("app: relaunch from JVM exit failed; allowing JVM shutdown");
}

static bool jni_check(JNIEnv *env, const char *what) {
    if (!env->ExceptionCheck()) return true;
    logf("jvm: exit hook %s failed", what);
    env->ExceptionClear();
    return false;
}

static bool install_exit_relaunch_hook(JNIEnv *env) {
    jclass loader_cls = env->FindClass("java/lang/ClassLoader");
    if (!loader_cls || !jni_check(env, "ClassLoader lookup")) {
        if (loader_cls) env->DeleteLocalRef(loader_cls);
        return false;
    }
    jmethodID get_loader = env->GetStaticMethodID(
        loader_cls, "getSystemClassLoader", "()Ljava/lang/ClassLoader;");
    if (!get_loader || !jni_check(env, "getSystemClassLoader")) {
        env->DeleteLocalRef(loader_cls);
        return false;
    }
    jobject loader = env->CallStaticObjectMethod(loader_cls, get_loader);
    if (!loader || !jni_check(env, "system class loader")) {
        if (loader) env->DeleteLocalRef(loader);
        env->DeleteLocalRef(loader_cls);
        return false;
    }
    jclass hook_cls = env->DefineClass(
        "tessel/ExitHook", loader,
        reinterpret_cast<const jbyte *>(tessel_exit_hook_class),
        static_cast<jsize>(tessel_exit_hook_class_len));
    env->DeleteLocalRef(loader);
    env->DeleteLocalRef(loader_cls);
    if (!hook_cls || !jni_check(env, "DefineClass")) {
        if (hook_cls) env->DeleteLocalRef(hook_cls);
        return false;
    }

    JNINativeMethod method;
    method.name = const_cast<char *>("run");
    method.signature = const_cast<char *>("()V");
    method.fnPtr = reinterpret_cast<void *>(
        reinterpret_cast<uintptr_t>(&tessel_exit_hook_run));
    if (env->RegisterNatives(hook_cls, &method, 1) != JNI_OK ||
        !jni_check(env, "RegisterNatives")) {
        env->DeleteLocalRef(hook_cls);
        return false;
    }
    jmethodID hook_ctor = env->GetMethodID(hook_cls, "<init>", "()V");
    if (!hook_ctor || !jni_check(env, "ExitHook constructor")) {
        env->DeleteLocalRef(hook_cls);
        return false;
    }
    jobject hook = env->NewObject(hook_cls, hook_ctor);
    env->DeleteLocalRef(hook_cls);
    if (!hook || !jni_check(env, "ExitHook allocation")) {
        if (hook) env->DeleteLocalRef(hook);
        return false;
    }

    jclass thread_cls = env->FindClass("java/lang/Thread");
    jmethodID thread_ctor = thread_cls
        ? env->GetMethodID(thread_cls, "<init>", "(Ljava/lang/Runnable;)V")
        : nullptr;
    if (!thread_cls || !thread_ctor || !jni_check(env, "Thread setup")) {
        if (thread_cls) env->DeleteLocalRef(thread_cls);
        env->DeleteLocalRef(hook);
        return false;
    }
    jobject thread = env->NewObject(thread_cls, thread_ctor, hook);
    env->DeleteLocalRef(hook);
    if (!thread || !jni_check(env, "shutdown thread allocation")) {
        if (thread) env->DeleteLocalRef(thread);
        env->DeleteLocalRef(thread_cls);
        return false;
    }

    jclass runtime_cls = env->FindClass("java/lang/Runtime");
    jmethodID get_runtime = runtime_cls
        ? env->GetStaticMethodID(runtime_cls, "getRuntime", "()Ljava/lang/Runtime;")
        : nullptr;
    jobject runtime = (runtime_cls && get_runtime)
        ? env->CallStaticObjectMethod(runtime_cls, get_runtime)
        : nullptr;
    jmethodID add_hook = runtime_cls
        ? env->GetMethodID(runtime_cls, "addShutdownHook", "(Ljava/lang/Thread;)V")
        : nullptr;
    bool ok = runtime_cls && get_runtime && runtime && add_hook &&
              jni_check(env, "Runtime shutdown hook lookup");
    if (ok) {
        env->CallVoidMethod(runtime, add_hook, thread);
        ok = jni_check(env, "addShutdownHook");
    }
    if (runtime) env->DeleteLocalRef(runtime);
    if (runtime_cls) env->DeleteLocalRef(runtime_cls);
    env->DeleteLocalRef(thread_cls);
    env->DeleteLocalRef(thread);
    if (ok) logf("jvm: shutdown-hook relaunch installed");
    return ok;
}

int jvm_run(const char *jre_dir, const char *cwd, const char *tmp_dir,
            const char *main_class,
            const char *const *jvm_opts, int n_jvm_opts,
            char *const *argv, int argc, char *err, int err_sz) {
    const double t0 = mono_ms();
    /* Capture native stderr (JVM fatal error reports, LWJGL native
     * diagnostics) at the fd level; it is not part of Java System.err. */
    {
        int flags = O_WRONLY | O_CREAT | O_APPEND;
#ifdef O_NOFOLLOW
        flags |= O_NOFOLLOW;
#endif
        int efd = open("/data/tessel/jvm_stderr.log", flags, 0644);
        if (efd >= 0) {
            (void)fchmod(efd, 0644);
            dup2(efd, 2);
            if (efd != 2) close(efd);
        }
    }
    char path[512];
    snprintf(path, sizeof(path), "%s/lib/server/libjvm.prx", jre_dir);
    logf("jvm: loading %s (t=%.0fms)", path, mono_ms() - t0);
    int32_t mod = (int32_t)sceKernelLoadStartModule(path, 0, NULL, 0, NULL, NULL);
    if (mod < 0) {
        snprintf(err, err_sz, "libjvm.prx load failed 0x%08x", (unsigned)mod);
        logf("jvm: %s", err);
        return -1;
    }

    ConfigureFn configure = (ConfigureFn)sym(mod, "orbis_configure_runtime_v2");
    SetLogFn setlog = (SetLogFn)sym(mod, "orbis_set_debug_log");
    InitFn initializers = (InitFn)sym(mod, "orbis_run_initializers");
    CreateVMFn create_vm = (CreateVMFn)sym(mod, "JNI_CreateJavaVM");
    if (!configure || !initializers || !create_vm) {
        snprintf(err, err_sz, "libjvm.prx missing symbols");
        logf("jvm: %s", err);
        return -1;
    }
    // Orbis JDK verbose native tracing logs every class/JAR read, park and JIT
    // task (84k lines / 8 MiB in the first 18 s) and noticeably slows boot.
    // Keep it opt-in for debugging by creating /data/tessel/jvm_native_debug.
    if (setlog && access("/data/tessel/jvm_native_debug", F_OK) == 0)
        setlog("/data/tessel/jvm-native.log");
    int rc = configure(jre_dir, cwd, tmp_dir);
    logf("jvm: configure rc=%d (t=%.0fms)", rc, mono_ms() - t0);
    if (rc < 0) {
        snprintf(err, err_sz, "runtime configure failed %d", rc);
        return -1;
    }
    rc = initializers();
    logf("jvm: initializers rc=%d (t=%.0fms)", rc, mono_ms() - t0);
    if (rc < 0) {
        snprintf(err, err_sz, "runtime initializers failed %d", rc);
        return -1;
    }

    std::vector<std::string> opts;
    opts.reserve((size_t)(n_jvm_opts > 0 ? n_jvm_opts : 0) + 3);
    opts.push_back(std::string("-Djava.home=") + jre_dir);
    opts.push_back(std::string("-Djava.io.tmpdir=") + tmp_dir);
    opts.push_back(std::string("-Duser.home=") + cwd);
    opts.push_back(std::string("-Duser.dir=") + cwd);
    opts.push_back("-XX:ErrorFile=/data/tessel/hs_err_%p.log");
    for (int i = 0; i < n_jvm_opts; i++) {
        if (jvm_opts && jvm_opts[i]) opts.push_back(jvm_opts[i]);
    }
    std::vector<JavaVMOption> jopts;
    jopts.reserve(opts.size());
    for (auto &o : opts) {
        JavaVMOption jo;
        jo.optionString = const_cast<char *>(o.c_str());
        jo.extraInfo = NULL;
        jopts.push_back(jo);
    }
    JavaVMInitArgs args;
    memset(&args, 0, sizeof(args));
    args.version = JNI_VERSION_1_8;
    args.nOptions = (jint)jopts.size();
    args.options = jopts.data();
    args.ignoreUnrecognized = JNI_FALSE;

    JavaVM *vm = NULL;
    JNIEnv *env = NULL;
    logf("jvm: creating VM (t=%.0fms)", mono_ms() - t0);
    jint jrc = create_vm(&vm, (void **)&env, &args);
    logf("jvm: JNI_CreateJavaVM rc=%d vm=%p env=%p (t=%.0fms)", (int)jrc, (void *)vm, (void *)env, mono_ms() - t0);
    if (jrc != 0 || !env) {
        snprintf(err, err_sz, "JNI_CreateJavaVM failed %d", (int)jrc);
        return -1;
    }

    // The game's stdout/stderr are otherwise lost on the console.
    {
        jclass fos = env->FindClass("java/io/FileOutputStream");
        if (env->ExceptionCheck()) { env->ExceptionClear(); fos = NULL; }
        jclass ps = env->FindClass("java/io/PrintStream");
        if (env->ExceptionCheck()) { env->ExceptionClear(); ps = NULL; }
        jclass sys = env->FindClass("java/lang/System");
        if (env->ExceptionCheck()) { env->ExceptionClear(); sys = NULL; }
        jclass str = env->FindClass("java/lang/String");
        if (env->ExceptionCheck()) { env->ExceptionClear(); str = NULL; }

        jmethodID fos_ctor = NULL;
        jmethodID ps_ctor = NULL;
        jmethodID set_out = NULL;
        jmethodID set_err = NULL;
        jstring jpath = NULL;
        jobject stream = NULL;
        jobject out = NULL;

        if (fos && ps && sys && str) {
            fos_ctor = env->GetMethodID(fos, "<init>", "(Ljava/lang/String;Z)V");
            if (env->ExceptionCheck()) env->ExceptionClear();
            ps_ctor = env->GetMethodID(ps, "<init>", "(Ljava/io/OutputStream;Z)V");
            if (env->ExceptionCheck()) env->ExceptionClear();
            set_out = env->GetStaticMethodID(sys, "setOut", "(Ljava/io/PrintStream;)V");
            if (env->ExceptionCheck()) env->ExceptionClear();
            set_err = env->GetStaticMethodID(sys, "setErr", "(Ljava/io/PrintStream;)V");
            if (env->ExceptionCheck()) env->ExceptionClear();

            jpath = env->NewStringUTF("/data/tessel/java.log");
            if (env->ExceptionCheck()) env->ExceptionClear();
            if (fos_ctor && jpath) {
                stream = env->NewObject(fos, fos_ctor, jpath, JNI_TRUE);
                if (env->ExceptionCheck()) { env->ExceptionClear(); stream = NULL; }
            }
            if (stream && ps_ctor) {
                out = env->NewObject(ps, ps_ctor, stream, JNI_TRUE);
                if (env->ExceptionCheck()) { env->ExceptionClear(); out = NULL; }
            }
            if (out && set_out && set_err) {
                env->CallStaticVoidMethod(sys, set_out, out);
                if (env->ExceptionCheck()) env->ExceptionClear();
                env->CallStaticVoidMethod(sys, set_err, out);
                if (env->ExceptionCheck()) env->ExceptionClear();
            }
        }

        if (out) env->DeleteLocalRef(out);
        if (stream) env->DeleteLocalRef(stream);
        if (jpath) env->DeleteLocalRef(jpath);
        if (fos) env->DeleteLocalRef(fos);
        if (ps) env->DeleteLocalRef(ps);
        if (sys) env->DeleteLocalRef(sys);
        if (str) env->DeleteLocalRef(str);
        if (env->ExceptionCheck()) env->ExceptionClear();
    }

    install_exit_relaunch_hook(env);

    // FindClass wants the internal "a/b/C" form; main_class is dotted.
    if (!main_class) {
        snprintf(err, err_sz, "invalid main class name");
        logf("jvm: %s", err);
        return -1;
    }
    char cls_name[256];
    size_t cn = strlen(main_class);
    if (cn == 0 || cn >= sizeof(cls_name)) {
        snprintf(err, err_sz, "invalid main class name");
        logf("jvm: %s", err);
        return -1;
    }
    for (size_t i = 0; i <= cn; i++) cls_name[i] = main_class[i] == '.' ? '/' : main_class[i];
    jclass cls = env->FindClass(cls_name);
    if (env->ExceptionCheck()) {
        env->ExceptionDescribe();
        env->ExceptionClear();
        if (cls) env->DeleteLocalRef(cls);
        cls = NULL;
    }
    if (!cls) {
        snprintf(err, err_sz, "class not found: %s", main_class);
        logf("jvm: %s", err);
        return -1;
    }
    jmethodID mid = env->GetStaticMethodID(cls, "main", "([Ljava/lang/String;)V");
    if (env->ExceptionCheck()) {
        env->ExceptionDescribe();
        env->ExceptionClear();
        mid = NULL;
    }
    if (!mid) {
        env->DeleteLocalRef(cls);
        snprintf(err, err_sz, "main(String[]) not found");
        logf("jvm: %s", err);
        return -1;
    }
    jclass strcls = env->FindClass("java/lang/String");
    if (env->ExceptionCheck()) {
        env->ExceptionDescribe();
        env->ExceptionClear();
        if (strcls) env->DeleteLocalRef(strcls);
        strcls = NULL;
    }
    if (!strcls) {
        env->DeleteLocalRef(cls);
        snprintf(err, err_sz, "String class not found");
        logf("jvm: %s", err);
        return -1;
    }
    if (argc < 0) argc = 0;
    jobjectArray jargv = env->NewObjectArray(argc, strcls, NULL);
    if (env->ExceptionCheck()) {
        env->ExceptionDescribe();
        env->ExceptionClear();
        if (jargv) env->DeleteLocalRef(jargv);
        jargv = NULL;
    }
    if (!jargv) {
        env->DeleteLocalRef(strcls);
        env->DeleteLocalRef(cls);
        snprintf(err, err_sz, "could not allocate java main arguments");
        logf("jvm: %s", err);
        return -1;
    }
    for (int i = 0; i < argc; i++) {
        const char *arg = (argv && argv[i]) ? argv[i] : "";
        jstring s = env->NewStringUTF(arg);
        if (env->ExceptionCheck() || !s) {
            if (env->ExceptionCheck()) {
                env->ExceptionDescribe();
                env->ExceptionClear();
            }
            if (s) env->DeleteLocalRef(s);
            env->DeleteLocalRef(jargv);
            env->DeleteLocalRef(strcls);
            env->DeleteLocalRef(cls);
            snprintf(err, err_sz, "could not create java argument %d", i);
            logf("jvm: %s", err);
            return -1;
        }
        env->SetObjectArrayElement(jargv, i, s);
        env->DeleteLocalRef(s);
        if (env->ExceptionCheck()) {
            env->ExceptionDescribe();
            env->ExceptionClear();
            env->DeleteLocalRef(jargv);
            env->DeleteLocalRef(strcls);
            env->DeleteLocalRef(cls);
            snprintf(err, err_sz, "could not store java argument %d", i);
            logf("jvm: %s", err);
            return -1;
        }
    }
    logf("jvm: invoking %s.main (t=%.0fms)", main_class, mono_ms() - t0);
    // Minecraft (and its mods) creates profile game folders/files at launch.
    // A permissive umask makes those dirs 0777 and files 0666 for FTP access.
    // Keep it scoped to Main.main so launcher/JVM log files retain their modes.
    mode_t old_umask = umask(0);
    env->CallStaticVoidMethod(cls, mid, jargv);
    umask(old_umask);
    bool threw = env->ExceptionCheck() != 0;
    if (threw) {
        env->ExceptionDescribe();
        env->ExceptionClear();
        snprintf(err, err_sz, "java main threw");
        logf("jvm: %s (t=%.0fms)", err, mono_ms() - t0);
    }
    env->DeleteLocalRef(jargv);
    env->DeleteLocalRef(strcls);
    env->DeleteLocalRef(cls);
    if (threw) return -1;
    logf("jvm: main returned (t=%.0fms)", mono_ms() - t0);
    return 0;
}
