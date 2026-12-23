"""Build the HES APFS boot helper with a volatile Open Directory seed, preserving Apple trust modules."""
from pathlib import Path
import os, subprocess, struct, hashlib, runpy, sys, tempfile
root=Path(__file__).resolve().parents[2]
w=Path(sys.argv[1])
base=root/'private/d105-work/system-trust.bin'
assert hashlib.sha256(base.read_bytes()).hexdigest()=='002db2e6ee9000c891bad43247bfa9c55ad6d3b2ee62e6c0b9e1965e78926da6'
rt=runpy.run_path(str(root/'upstream/scripts/build-boot-runtime.py'))
with tempfile.TemporaryDirectory(dir=w) as tmp:
    tmp=Path(tmp)
    original=(root/'upstream/scripts/macos-boot-shims/apfs_boot_util.c').read_text()
    assert original.count('return 0;') == 1
    code = r'''
    if (geteuid() == 0) {
        int result = od_seed("/System/Library/OpenDirectory/Configurations/Search.plist",
                             "/System/Volumes/Data/Library/Preferences");
        fprintf(stderr, "HES OD seed status=%d\n", result);
    }
    return 0;
'''
    source=tmp/'apfs_boot_util.c'
    # Offline provisioning is independent of the hardware translation granule.
    source.write_text(original if os.getenv('HES_OFFLINE_OD')=='1' or rt['resolve_pagesize']()==16384 else '#include "od-seed.h"\n'+original.replace('return 0;',code))
    if os.getenv('HES_METAL')=='1' and os.getenv('HES_OFFLINE_OD')=='1':
        # Isolate constructors and binding failures from both required mount phases.
        probe=r'''
    const char *plugin = "/Library/GPUBundles/NativeAdrenoMetal.bundle/Contents/MacOS/NativeAdrenoMetal";
    if (argc == 2 && !strcmp(argv[1], "--hes-metal-check")) {
        alarm(30);
        char msg[96];
        const char start[] = "GPU PROBE LOAD START";
        (void)write(STDERR_FILENO, start, sizeof(start)-1);
        void *image = dlopen(plugin, RTLD_NOW | RTLD_LOCAL | RTLD_FIRST);
        void *principal = image ? dlsym(image, "OBJC_CLASS_$_NativeAdrenoMetalDevice") : NULL;
        const char *why = principal ? NULL : dlerror();
        const char *reason = why ? why : "";
        // Preserve the reason, rather than the repeated absolute dlopen path.
        const char *detail = strstr(reason, "): ");
        if (detail) reason = detail + 3;
        snprintf(msg, sizeof(msg), "GPU PROBE LOAD %d CLASS %d %.66s", !!image, !!principal, reason);
        for (char *s = msg; *s; ++s) if (*s < 32 || *s > 126) *s = ' ';
        (void)write(STDERR_FILENO, msg, strlen(msg));
        _exit(principal ? 0 : 1);
    }
    int visible = access(plugin, R_OK);
    int why = visible ? errno : 0;
    (void)dlerror();
    int ready = !visible && dlopen_preflight(plugin);
    const char *detail = ready || visible ? NULL : dlerror();
    char msg[96];
    snprintf(msg, sizeof(msg), "GPU PROBE access=%d ready=%d %.61s", why, ready, detail ? detail : "");
    for (char *s = msg; *s; ++s) if (*s < 32 || *s > 126) *s = ' ';
    (void)write(STDERR_FILENO, msg, strlen(msg));
    if (ready && argc == 2 && !strcmp(argv[1], "2")) {
        char self[] = "/System/Library/Filesystems/apfs.fs/Contents/Resources/apfs_boot_util";
        char *args[] = {self, "--hes-metal-check", NULL};
        char *env[] = {NULL};
        pid_t pid;
        int rc = posix_spawn(&pid, self, NULL, NULL, args, env);
        if (rc) {
            snprintf(msg, sizeof(msg), "GPU PROBE LOAD SPAWN ERR %d", rc);
            (void)write(STDERR_FILENO, msg, strlen(msg));
        }
    }
    return 0;
'''
        if os.getenv('HES_QUIET_BOOT')=='1':
            # No diagnostic subprocess or duplicate dlopen on the mount path.
            probe='    return 0;'
        source.write_text('#include <dlfcn.h>\n#include <errno.h>\n#include <unistd.h>\n#include <string.h>\n#include <spawn.h>\n'+original.replace('return 0;',probe))
    folder=tmp/'bootshim'
    folder.mkdir()
    exe=folder/'apfs_boot_util'
    sdk=subprocess.check_output(['xcrun','--sdk','macosx','--show-sdk-path'],text=True).strip()
    subprocess.run(['xcrun','--sdk','macosx','clang','-target','arm64e-apple-macos27.0',
                    '-isysroot',sdk,'-O2','-Wall','-Werror','-I',root/'hes/scripts',source,'-o',exe],check=True)
    subprocess.run(['codesign','--force','--sign','-','--pagesize',str(rt['resolve_pagesize']()),
                    '--identifier','org.unixnu.apfs_boot_util',exe],check=True)
    empty=tmp/'empty'
    empty.write_bytes(b'NGPUADD2'+struct.pack('<IIQ',0,0,24))
    metal=os.getenv('HES_METAL')=='1'
    packed_seed=metal and os.getenv('HES_AIR_PACK')=='1'
    if metal:
        empty=tmp/'metal.bin'
        assert os.getenv('HES_DESKTOP')=='1' and rt['resolve_pagesize']()==4096
        plugin=root/'private/gpu'
        bundle=plugin/'NativeAdrenoMetal.bundle'
        subprocess.run(['codesign','--verify','--strict',bundle],check=True)
        if packed_seed:
            import hes_air_pack
            assert os.getenv('HES_A840_ONLY')=='1'
            plugin=hes_air_pack.stage(tmp)
        rt['script']('make-gpu-addon.py','--publish','--no-daemon','--prefix','GPUBundles',
                     '--allow-no-shader-cache',empty,env=dict(os.environ,ADRENO_PLUGIN_DIR=str(plugin)))
    addon=tmp/'boot-shims.bin'
    rt['script']('addon-add-dir.py',empty,addon,'bootshim',folder)
    if packed_seed:
        hes_air_pack.store_text(addon)
    hashes=rt['addon_hashes'](addon,tmp/'verify')
    assert len(hashes)==1+int(metal) and (tmp/'verify/bootshim/apfs_boot_util').is_file()
    rt['script']('trust-append-module.py',base,w/'trust.bin',*hashes)
    addon.replace(w/'bootshim.bin')
    print('Boot addon CDHashes',hashes)
