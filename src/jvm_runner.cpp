// Minimal Orbis OpenJDK runner: loads lib/server/libjvm.prx and calls a Java main.
#include "jvm_runner.h"
#include "diagnostics.h"
#include "log.h"
#include "startup_timeline.h"
#include "relaunch.h"
#include "crash_report.h"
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
    if (!crash_marker_mark_normal_jvm_exit(CRASH_MARKER_PATH))
        logf("app: could not record normal JVM exit in launch marker");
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

static void jvm_diag_option(JNIEnv *env, jobject bean, jmethodID getter,
                            const char *name, char *out, size_t out_sz) {
    if (!out || out_sz == 0) return;
    snprintf(out, out_sz, "?");
    if (!env || !bean || !getter) return;
    jstring jname = env->NewStringUTF(name);
    if (!jname) {
        if (env->ExceptionCheck()) env->ExceptionClear();
        return;
    }
    jobject opt = env->CallObjectMethod(bean, getter, jname);
    env->DeleteLocalRef(jname);
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        if (opt) env->DeleteLocalRef(opt);
        return;
    }
    if (!opt) return;
    jclass cls = env->GetObjectClass(opt);
    jmethodID get_value =
        cls ? env->GetMethodID(cls, "getValue", "()Ljava/lang/String;") : NULL;
    if (env->ExceptionCheck()) {
        env->ExceptionClear();
        get_value = NULL;
    }
    if (get_value) {
        jstring val = (jstring)env->CallObjectMethod(opt, get_value);
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            val = NULL;
        }
        if (val) {
            const char *s = env->GetStringUTFChars(val, NULL);
            if (s) {
                snprintf(out, out_sz, "%s", s);
                env->ReleaseStringUTFChars(val, s);
            }
            env->DeleteLocalRef(val);
        }
    }
    if (cls) env->DeleteLocalRef(cls);
    env->DeleteLocalRef(opt);
}

// Diagnostic logging (opt-in via /data/tessel/diagnostics.cfg): record the
// processor count the JVM/Java runtime sees plus GC and JIT thread counts.
// F3's CPU count comes from OSHI, not from these values, so this is for
// verifying JVM ergonomics without changing any launch flags.
static void jvm_log_diagnostics(JNIEnv *env) {
    if (!env) return;
    jint runtime_cpus = -1;
    jclass rt = env->FindClass("java/lang/Runtime");
    if (rt && !env->ExceptionCheck()) {
        jmethodID get_rt = env->GetStaticMethodID(
            rt, "getRuntime", "()Ljava/lang/Runtime;");
        jmethodID avail =
            get_rt ? env->GetMethodID(rt, "availableProcessors", "()I") : NULL;
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            get_rt = NULL;
            avail = NULL;
        }
        if (get_rt && avail) {
            jobject jrt = env->CallStaticObjectMethod(rt, get_rt);
            if (env->ExceptionCheck()) {
                env->ExceptionClear();
                jrt = NULL;
            }
            if (jrt) {
                jint n = env->CallIntMethod(jrt, avail);
                if (env->ExceptionCheck()) env->ExceptionClear();
                else runtime_cpus = n;
                env->DeleteLocalRef(jrt);
            }
        }
    } else if (env->ExceptionCheck()) {
        env->ExceptionClear();
    }
    if (rt) env->DeleteLocalRef(rt);

    jint osbean_cpus = -1;
    jint thread_count = -1;
    jclass mf = env->FindClass("java/lang/management/ManagementFactory");
    if (mf && !env->ExceptionCheck()) {
        jmethodID get_os = env->GetStaticMethodID(
            mf, "getOperatingSystemMXBean",
            "()Ljava/lang/management/OperatingSystemMXBean;");
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            get_os = NULL;
        }
        if (get_os) {
            jobject osb = env->CallStaticObjectMethod(mf, get_os);
            if (env->ExceptionCheck()) {
                env->ExceptionClear();
                osb = NULL;
            }
            if (osb) {
                jclass ocls = env->GetObjectClass(osb);
                jmethodID get_avail = ocls ? env->GetMethodID(
                    ocls, "getAvailableProcessors", "()I") : NULL;
                if (env->ExceptionCheck()) {
                    env->ExceptionClear();
                    get_avail = NULL;
                }
                if (get_avail) {
                    jint n = env->CallIntMethod(osb, get_avail);
                    if (env->ExceptionCheck()) env->ExceptionClear();
                    else osbean_cpus = n;
                }
                if (ocls) env->DeleteLocalRef(ocls);
                env->DeleteLocalRef(osb);
            }
        }
        jmethodID get_tm = env->GetStaticMethodID(
            mf, "getThreadMXBean",
            "()Ljava/lang/management/ThreadMXBean;");
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            get_tm = NULL;
        }
        if (get_tm) {
            jobject tmb = env->CallStaticObjectMethod(mf, get_tm);
            if (env->ExceptionCheck()) {
                env->ExceptionClear();
                tmb = NULL;
            }
            if (tmb) {
                jclass tcls = env->GetObjectClass(tmb);
                jmethodID get_tc =
                    tcls ? env->GetMethodID(tcls, "getThreadCount", "()I") : NULL;
                if (env->ExceptionCheck()) {
                    env->ExceptionClear();
                    get_tc = NULL;
                }
                if (get_tc) {
                    jint n = env->CallIntMethod(tmb, get_tc);
                    if (env->ExceptionCheck()) env->ExceptionClear();
                    else thread_count = n;
                }
                if (tcls) env->DeleteLocalRef(tcls);
                env->DeleteLocalRef(tmb);
            }
        }
    } else if (env->ExceptionCheck()) {
        env->ExceptionClear();
    }
    if (mf) env->DeleteLocalRef(mf);

    char opt_active[64] = "?", opt_parallel_gc[64] = "?",
         opt_conc_gc[64] = "?", opt_compiler[64] = "?",
         opt_use_parallel[64] = "?", opt_use_g1[64] = "?",
         opt_use_serial[64] = "?", opt_tiered[64] = "?";
    jclass hs = env->FindClass("com/sun/management/HotSpotDiagnosticMXBean");
    if (hs && !env->ExceptionCheck()) {
        jmethodID get_platform = NULL;
        jclass mf2 = env->FindClass("java/lang/management/ManagementFactory");
        if (mf2 && !env->ExceptionCheck()) {
            get_platform = env->GetStaticMethodID(
                mf2, "getPlatformMXBean",
                "(Ljava/lang/Class;)Ljava/lang/Object;");
            if (env->ExceptionCheck()) {
                env->ExceptionClear();
                get_platform = NULL;
            }
            if (get_platform) {
                jobject bean =
                    env->CallStaticObjectMethod(mf2, get_platform, hs);
                if (env->ExceptionCheck()) {
                    env->ExceptionClear();
                    bean = NULL;
                }
                if (bean) {
                    jmethodID get_opt = env->GetMethodID(
                        hs, "getVMOption",
                        "(Ljava/lang/String;)Lcom/sun/management/HotSpotDiagnosticMXBean$VMOption;");
                    if (env->ExceptionCheck()) {
                        env->ExceptionClear();
                        get_opt = NULL;
                    }
                    if (get_opt) {
                        jvm_diag_option(env, bean, get_opt, "ActiveProcessorCount",
                                        opt_active, sizeof(opt_active));
                        jvm_diag_option(env, bean, get_opt, "ParallelGCThreads",
                                        opt_parallel_gc, sizeof(opt_parallel_gc));
                        jvm_diag_option(env, bean, get_opt, "ConcGCThreads",
                                        opt_conc_gc, sizeof(opt_conc_gc));
                        jvm_diag_option(env, bean, get_opt, "CICompilerCount",
                                        opt_compiler, sizeof(opt_compiler));
                        jvm_diag_option(env, bean, get_opt, "UseParallelGC",
                                        opt_use_parallel, sizeof(opt_use_parallel));
                        jvm_diag_option(env, bean, get_opt, "UseG1GC", opt_use_g1,
                                        sizeof(opt_use_g1));
                        jvm_diag_option(env, bean, get_opt, "UseSerialGC",
                                        opt_use_serial, sizeof(opt_use_serial));
                        jvm_diag_option(env, bean, get_opt, "TieredCompilation",
                                        opt_tiered, sizeof(opt_tiered));
                    }
                    env->DeleteLocalRef(bean);
                }
            }
        } else if (env->ExceptionCheck()) {
            env->ExceptionClear();
        }
        if (mf2) env->DeleteLocalRef(mf2);
    } else if (env->ExceptionCheck()) {
        env->ExceptionClear();
    }
    if (hs) env->DeleteLocalRef(hs);

    logf("jvm: diag processors runtime=%d osbean=%d active_processor_count=%s",
         (int)runtime_cpus, (int)osbean_cpus, opt_active);
    logf("jvm: diag threads gc=%s gc_concurrent=%s jit=%s total=%d",
         opt_parallel_gc, opt_conc_gc, opt_compiler, (int)thread_count);
    logf("jvm: diag gc_flags parallel=%s g1=%s serial=%s tiered=%s",
         opt_use_parallel, opt_use_g1, opt_use_serial, opt_tiered);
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
    startup_timeline_mark("jvm:load");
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
    startup_timeline_mark("jvm:configure");
    int rc = configure(jre_dir, cwd, tmp_dir);
    logf("jvm: configure rc=%d (t=%.0fms)", rc, mono_ms() - t0);
    if (rc < 0) {
        snprintf(err, err_sz, "runtime configure failed %d", rc);
        return -1;
    }
    startup_timeline_mark("jvm:init");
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
    startup_timeline_mark("jvm:create_vm");
    logf("jvm: creating VM (t=%.0fms)", mono_ms() - t0);
    jint jrc = create_vm(&vm, (void **)&env, &args);
    logf("jvm: JNI_CreateJavaVM rc=%d vm=%p env=%p (t=%.0fms)", (int)jrc, (void *)vm, (void *)env, mono_ms() - t0);
    if (jrc != 0 || !env) {
        snprintf(err, err_sz, "JNI_CreateJavaVM failed %d", (int)jrc);
        return -1;
    }
    startup_timeline_mark("jvm:setup");

    {
        DiagnosticsSettings diag;
        diagnostics_defaults(&diag);
        if (diagnostics_load("/data/tessel/diagnostics.cfg", &diag) &&
            diag.verbose_logs)
            jvm_log_diagnostics(env);
    }
    startup_timeline_mark("jvm:redirect");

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
    startup_timeline_mark("jvm:exithook");

    install_exit_relaunch_hook(env);
    startup_timeline_mark("jvm:find_main");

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
    startup_timeline_mark("jvm:args");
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
    startup_timeline_mark("jvm:start_main");
    // Minecraft (and its mods) creates profile game folders/files at launch.
    // A permissive umask makes those dirs 0777 and files 0666 for FTP access.
    // Keep it scoped to Main.main so launcher/JVM log files retain their modes.
    mode_t old_umask = umask(0);
    env->CallStaticVoidMethod(cls, mid, jargv);
    umask(old_umask);
    startup_timeline_mark("jvm:main_return");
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
