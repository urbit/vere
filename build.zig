const std = @import("std");

const CdbGenStep = struct {
    step: std.Build.Step,
    b: *std.Build,
    frags_dir: []const u8,
    out_path: []const u8,

    pub fn create(b: *std.Build, frags_dir: []const u8, out_path: []const u8) *CdbGenStep {
        const self = b.allocator.create(CdbGenStep) catch @panic("OOM");
        self.* = .{
            .step = std.Build.Step.init(.{
                .id = .custom,
                .name = "gen-compile-commands",
                .owner = b,
                .makeFn = make,
            }),
            .b = b,
            .frags_dir = frags_dir,
            .out_path = out_path,
        };
        return self;
    }

    fn make(step: *std.Build.Step, _: std.Build.Step.MakeOptions) anyerror!void {
        const self: *CdbGenStep = @fieldParentPtr("step", step);

        var cwd = std.fs.cwd();

        // Open fragments directory (created by zig via -gen-cdb-fragment-path).
        //
        // Fragments are a side effect of compilation, so a fully cached build
        // produces none and the directory may legitimately be absent. That is
        // not an error, but it must not silently truncate an existing database
        // to nothing either -- say so and leave the file alone.
        var dir = cwd.openDir(self.frags_dir, .{ .iterate = true }) catch {
            std.log.warn(
                "compile-commands: nothing compiled this run, leaving {s} unchanged",
                .{self.out_path},
            );
            return;
        };
        defer dir.close();

        // Write compile_commands.json as a JSON array of fragment objects.
        var out_file = try cwd.createFile(self.out_path, .{ .truncate = true });
        defer out_file.close();
        var write_buffer: [4096]u8 = undefined;

        var ww = out_file.writer(&write_buffer);
        const w = &ww.interface;

        // A source compiled again with other flags leaves its old fragment
        // behind: an include directory of generated headers (-Dska-jit's
        // stencils) moves whenever what it is generated from changes. Keep
        // the newest fragment of each source and delete the others, or clangd
        // takes whichever it reads first.
        const Frag = struct { name: []const u8, mtime: i128, json: []const u8 };
        var newest = std.StringArrayHashMap(Frag).init(self.b.allocator);

        var it = dir.iterate();
        while (try it.next()) |ent| {
            if (ent.kind != .file) continue;

            // zig emits one JSON object per file
            var frag_file = try dir.openFile(ent.name, .{});
            defer frag_file.close();

            const frag = try frag_file.readToEndAlloc(self.b.allocator, 1024 * 1024);

            // zig terminates each fragment with a trailing comma; strip it so
            // joining them doesn't emit "},,{" (and a trailing comma before
            // the closing bracket), which makes the whole file invalid JSON
            // and silently drops the database in clangd.
            const trimmed = std.mem.trim(u8, frag, " \t\r\n,");
            if (trimmed.len == 0) continue;

            const src = try std.json.parseFromSliceLeaky(
                struct { file: []const u8 },
                self.b.allocator,
                trimmed,
                .{ .ignore_unknown_fields = true },
            );
            const new: Frag = .{
                .name = try self.b.allocator.dupe(u8, ent.name),
                .mtime = (try frag_file.stat()).mtime,
                .json = trimmed,
            };
            const got = try newest.getOrPut(src.file);
            if (got.found_existing) {
                if (got.value_ptr.mtime > new.mtime) {
                    try dir.deleteFile(new.name);
                    continue;
                }
                try dir.deleteFile(got.value_ptr.name);
            }
            got.value_ptr.* = new;
        }

        try w.writeByte('[');
        for (newest.values(), 0..) |frag, i| {
            if (i != 0) try w.writeByte(',');
            try w.writeAll(frag.json);
        }
        try w.writeAll("]\n");
        try w.flush();

        // The fragment directory is deliberately kept. Zig only emits a
        // fragment for a translation unit it actually compiles, so deleting it
        // here would mean an incremental build regenerates the database from
        // just the handful of files that happened to rebuild. Accumulating
        // instead makes the database the union of everything compiled so far,
        // which is sound because the directory name pins the flags (see
        // cdbFragDir). Stale entries for deleted sources are harmless to
        // clangd; remove the directory to start over.
    }
};

/// Fragment directory for this build's compile commands.
///
/// Fragments accumulate across builds, which is only sound if every fragment
/// in a directory was produced with identical flags, otherwise clangd would
/// silently pick whichever translation units it saw first. So the directory
/// name carries a hash of everything feeding those flags: BuildCfg by
/// reflection, so options added later are covered without touching this, plus
/// the target and optimize mode.
fn cdbFragDir(
    b: *std.Build,
    target: std.Build.ResolvedTarget,
    optimize: std.builtin.OptimizeMode,
    cfg: BuildCfg,
) []const u8 {
    var h = std.hash.Wyhash.init(0);

    inline for (std.meta.fields(BuildCfg)) |f| {
        h.update(f.name);
        const val = @field(cfg, f.name);
        switch (@TypeOf(val)) {
            bool => h.update(&[_]u8{@intFromBool(val)}),
            []const u8 => h.update(val),
            []const []const u8 => for (val) |s| h.update(s),
            else => @compileError("cdbFragDir: unhandled BuildCfg field '" ++ f.name ++ "'"),
        }
    }

    const t = target.result;
    h.update(@tagName(t.cpu.arch));
    h.update(@tagName(t.os.tag));
    h.update(@tagName(t.abi));
    h.update(@tagName(optimize));

    return b.fmt("cdb-{x}", .{h.final()});
}

const VERSION = "5.0";

const main_targets: []const std.Target.Query = &[_]std.Target.Query{
    .{ .cpu_arch = .aarch64, .os_tag = .macos, .abi = null },
    .{ .cpu_arch = .x86_64, .os_tag = .macos, .abi = null },
    .{ .cpu_arch = .aarch64, .os_tag = .linux, .abi = .musl },
    .{ .cpu_arch = .x86_64, .os_tag = .linux, .abi = .musl },
    .{ .cpu_arch = .x86_64, .os_tag = .windows, .abi = .gnu },
};

const supported_targets: []const std.Target.Query = &[_]std.Target.Query{
    .{ .cpu_arch = .aarch64, .os_tag = .macos, .abi = null },
    .{ .cpu_arch = .x86_64, .os_tag = .macos, .abi = null },
    .{ .cpu_arch = .aarch64, .os_tag = .linux, .abi = .musl },
    .{ .cpu_arch = .x86_64, .os_tag = .linux, .abi = .musl },
    .{ .cpu_arch = .aarch64, .os_tag = .linux, .abi = .gnu },
    .{ .cpu_arch = .x86_64, .os_tag = .linux, .abi = .gnu },
    .{ .cpu_arch = .x86_64, .os_tag = .linux, .abi = .gnu, .glibc_version = std.SemanticVersion{ .major = 2, .minor = 27, .patch = 0 } },
    .{ .cpu_arch = .x86_64, .os_tag = .windows, .abi = .gnu },
    .{ .cpu_arch = .aarch64, .os_tag = .freebsd, .abi = null },
    .{ .cpu_arch = .x86_64, .os_tag = .freebsd, .abi = null },
};

const targets: []const std.Target.Query = main_targets;

const BuildCfg = struct {
    version: []const u8,
    pace: []const u8,
    binary_name: []const u8,
    flags: []const []const u8 = &.{},
    include_test_steps: bool = true,
    cpu_dbg: bool = false,
    mem_dbg: bool = false,
    c3dbg: bool = false,
    snapshot_validation: bool = false,
    urth_mass: bool = false,
    ska_stat: bool = false,
    ska_verbose: bool = false,
    ska_zero: bool = false,
    ska_jit: bool = false,
    ska_no_stencils: bool = false,
    ubsan: bool = false,
    asan: bool = false,
    vere64: bool = false,
    tracy_enable: bool = false,
    tracy_callstack: bool = false,
    tracy_no_exit: bool = false,
    gen_cdb: bool = false,
    no_lto: bool = false,
};

pub fn build(b: *std.Build) !void {
    const target = b.standardTargetOptions(.{ .whitelist = supported_targets });
    var optimize = b.standardOptimizeOption(.{});

    //
    // Additional Project-Specific Options
    //

    const all = b.option(bool, "all", "Build all targets") orelse false;

    const release = b.option(bool, "release", "Build for release") orelse false;
    if (release) optimize = .ReleaseFast;

    const Pace = enum { once, live, soon, edge };
    const pace = @tagName(b.option(
        Pace,
        "pace",
        "Release train (Default: once)",
    ) orelse if (release) Pace.live else Pace.once);

    const copts: []const []const u8 = b.option(
        []const []const u8,
        "copt",
        "Provide additional compiler flags",
    ) orelse &.{};

    const cpu_dbg = b.option(
        bool,
        "cpu-dbg",
        "Enable cpu debug mode (-DU3_CPU_DEBUG)",
    ) orelse false;

    const mem_dbg = b.option(
        bool,
        "mem-dbg",
        "Enable memory debug mode (-DU3_MEMORY_DEBUG)",
    ) orelse false;

    const c3dbg = b.option(
        bool,
        "c3dbg",
        "Enable debug assertions (-DC3DBG)",
    ) orelse false;

    const snapshot_validation = b.option(
        bool,
        "snapshot-validation",
        "Enable snapshot validation (-DU3_SNAPSHOT_VALIDATION)",
    ) orelse false;

    const urth_mass = b.option(
        bool,
        "urth-mass",
        "Enable |mass in urth process (-DU3_URTH_MASS)",
    ) orelse false;

    const ska_stat = b.option(
        bool,
        "ska-stat",
        "Count compiled nock events (-DU3NC_STAT)",
    ) orelse false;

    const ska_verbose = b.option(
        bool,
        "ska-verbose",
        "Dump compiled nock programs (-DU3NC_VERBOSE)",
    ) orelse false;

    const ska_zero = b.option(
        bool,
        "ska-zero",
        "Zero the slots compiled nock empties, as checking builds do (-DU3NC_ZERO)",
    ) orelse false;

    const ska_jit = b.option(
        bool,
        "ska-jit",
        "Native code for compiled nock (-DU3NC_JIT)",
    ) orelse false;

    const ska_no_stencils = b.option(
        bool,
        "ska-no-stencils",
        "With -Dska-jit: the emitter alone, as on every target but x86-64 Linux (-DU3NC_NOSTEN)",
    ) orelse false;

    const binary_name = b.option(
        []const u8,
        "binary-name",
        "Binary name (Default: urbit)",
    ) orelse "urbit";

    const asan = if (target.query.isNative())
        b.option(
            bool,
            "asan",
            "Enable address sanitizer (native only, requires llvm@18)",
        ) orelse false
    else
        false;

    const ubsan = if (target.query.isNative())
        b.option(
            bool,
            "ubsan",
            "Enable undefined behavior sanitizer (native only, requires llvm@18)",
        ) orelse false
    else
        false;

    const vere64 = b.option(
        bool,
        "vere64",
        "Compile in 64-bit mode",
    ) orelse false;

    const no_lto = 
        b.option(bool, "no-lto", "Supress link-time optimizations") orelse false
        or target.result.os.tag == .macos;

    const tracy_enable = b.option(bool, "tracy", "Enable Tracy profiler") orelse false;
    const tracy_callstack = b.option(bool, "tracy-callstack", "Enable Tracy callstack capture") orelse false;
    const tracy_no_exit = b.option(bool, "tracy-no-exit", "Wait for profiler connection before exiting") orelse false;

    // Parse short git rev (best-effort: in a git submodule `.git` is a gitlink
    // file and a tarball build has no `.git` at all, so this read can fail; fall
    // back to a placeholder rev. A release build does not embed the rev anyway.)
    var git_rev: [7]u8 = [_]u8{'0'} ** 7;
    if (std.fs.cwd().openFile(".git/logs/HEAD", .{})) |file| {
        defer file.close();
        var buf: [4096]u8 = undefined;
        var reader = file.reader(&buf);
        // Each reflog line starts "<old sha> <new sha> "; the last line's
        // new sha is the current HEAD.
        while (reader.interface.takeDelimiterInclusive('\n')) |line| {
            if (line.len >= 48)
                @memcpy(&git_rev, line[41..48]);
        } else |err| if (err != error.EndOfStream) return err;
    } else |_| {}

    // Binary version
    const version = if (!release)
        VERSION ++ "-" ++ git_rev
    else
        VERSION;

    const gen_cdb = b.option(bool, "generate-commands", "generate compile_commands.json fragments") orelse false;

    //
    // Build
    //

    const build_cfg: BuildCfg = .{
        .version = version,
        .pace = pace,
        .flags = copts,
        .binary_name = binary_name,
        .cpu_dbg = cpu_dbg,
        .mem_dbg = mem_dbg,
        .c3dbg = c3dbg,
        .snapshot_validation = snapshot_validation,
        .urth_mass = urth_mass,
        .ska_stat = ska_stat,
        .ska_verbose = ska_verbose,
        .ska_zero = ska_zero,
        .ska_jit = ska_jit,
        .ska_no_stencils = ska_no_stencils,
        .asan = asan,
        .ubsan = ubsan,
        .vere64 = vere64,
        .tracy_enable = tracy_enable,
        .tracy_callstack = tracy_callstack,
        .tracy_no_exit = tracy_no_exit,
        .include_test_steps = !all,
        .gen_cdb = gen_cdb,
        .no_lto = no_lto,
    };

    if (all) {
        for (targets) |t| {
            var build_cfg_copy: BuildCfg = build_cfg;
            build_cfg_copy.no_lto = build_cfg_copy.no_lto or (t.os_tag == .macos);
            try buildBinary(b, b.resolveTargetQuery(t), optimize, build_cfg_copy);
        }
    } else {
        const t = target.result;
        try buildBinary(
            b,
            if (t.os.tag == .linux and
                target.query.isNative() and
                !asan and !ubsan)
                b.resolveTargetQuery(.{ .abi = .musl })
            else
                target,
            optimize,
            build_cfg,
        );
    }
}

fn buildBinary(
    b: *std.Build,
    target: std.Build.ResolvedTarget,
    optimize: std.builtin.OptimizeMode,
    cfg: BuildCfg,
) !void {
    const t = target.result;

    //
    // Global C Opts
    // TODO: Propagate these to all 3rd party dependencies
    //

    var global_flags = std.array_list.Managed([]const u8).init(b.allocator);
    defer global_flags.deinit();

    try global_flags.appendSlice(cfg.flags);
    try global_flags.appendSlice(&.{
        "-g3",
        "-Wall",
        "-Werror",
    });

    const cdb_dir = if (cfg.gen_cdb)
        cdbFragDir(b, target, optimize, cfg)
    else
        "";

    if (cfg.gen_cdb) {
        try global_flags.append("-gen-cdb-fragment-path");
        try global_flags.append(cdb_dir);
    }

    if (!cfg.asan and !cfg.ubsan) {
        try global_flags.appendSlice(&.{
            "-fno-sanitize=all",
        });
        if (t.os.tag == .windows) {
            try global_flags.appendSlice(&.{
                "-Qunused-arguments",
            });
        }
    }

    if (cfg.asan and !cfg.ubsan)
        try global_flags.appendSlice(&.{
            "-Wno-deprecated",
            "-fsanitize=address",
            "-fno-sanitize=undefined",
            "-fno-sanitize-trap=undefined",
        });

    if (!cfg.asan and cfg.ubsan)
        try global_flags.appendSlice(&.{
            "-fsanitize=undefined",
            "-fno-sanitize-trap=undefined",
        });

    if (cfg.asan and cfg.ubsan)
        try global_flags.appendSlice(&.{
            "-Wno-deprecated",
            "-fsanitize=address",
            "-fsanitize=undefined",
            "-fno-sanitize-trap=undefined",
        });

    //
    //  C Opts for Urbit PKGs And Binary
    //

    var urbit_flags = std.array_list.Managed([]const u8).init(b.allocator);
    defer urbit_flags.deinit();

    try urbit_flags.appendSlice(global_flags.items);
    try urbit_flags.appendSlice(&.{
        "-Wimplicit-fallthrough",
        "-Wno-deprecated-non-prototype",
        "-Wno-gnu-binary-literal",
        "-Wno-gnu-empty-initializer",
        "-Wno-gnu-statement-expression",
        "-Wno-unused-variable",
        "-Wno-unused-function",
        "-Wno-gnu",
        "-fno-omit-frame-pointer",
        "-fms-extensions",
        "-DU3_GUARD_PAGE", // pkg_noun
        "-DU3_OS_ENDIAN_little=1", // pkg_c3
        "-DU3_OS_PROF=1", // pkg_c3
    });

    if (cfg.cpu_dbg)
        try urbit_flags.appendSlice(&.{"-DU3_CPU_DEBUG"});

    if (cfg.mem_dbg)
        try urbit_flags.appendSlice(&.{"-DU3_MEMORY_DEBUG"});

    if (cfg.c3dbg)
        try urbit_flags.appendSlice(&.{"-DC3DBG"});

    if (cfg.snapshot_validation)
        try urbit_flags.appendSlice(&.{"-DU3_SNAPSHOT_VALIDATION"});

    if (cfg.vere64)
        try urbit_flags.appendSlice(&.{"-DVERE64"});

    if (cfg.urth_mass)
        try urbit_flags.appendSlice(&.{"-DU3_URTH_MASS"});

    if (cfg.ska_stat)
        try urbit_flags.appendSlice(&.{"-DU3NC_STAT"});

    if (cfg.ska_verbose)
        try urbit_flags.appendSlice(&.{"-DU3NC_VERBOSE"});

    if (cfg.ska_zero)
        try urbit_flags.appendSlice(&.{"-DU3NC_ZERO"});

    //  the stencils are x86-64 ELF; elsewhere native code is the
    //  emitter's alone
    //
    if (cfg.ska_jit) {
        try urbit_flags.appendSlice(&.{"-DU3NC_JIT"});
        if (cfg.ska_no_stencils or t.cpu.arch != .x86_64 or t.os.tag != .linux)
            try urbit_flags.appendSlice(&.{"-DU3NC_NOSTEN"});
    }

    if (cfg.tracy_enable) {
        try urbit_flags.appendSlice(&.{"-DTRACY_ENABLE"});
        if (cfg.tracy_callstack) {
            try urbit_flags.appendSlice(&.{"-DTRACY_CALLSTACK"});
        }
        if (cfg.tracy_no_exit) {
            try urbit_flags.appendSlice(&.{"-DTRACY_NO_EXIT"});
        }
    }

    if (t.cpu.arch == .aarch64) {
        try urbit_flags.appendSlice(&.{
            "-DU3_CPU_aarch64=1",
        });
    }

    if (t.os.tag == .macos) {
        try urbit_flags.appendSlice(&.{
            "-DU3_OS_osx=1",
            "-DENT_GETENTROPY_SYSRANDOM", // pkg_ent
        });
    }

    if (t.os.tag == .linux) {
        try urbit_flags.appendSlice(&.{
            "-DU3_OS_linux=1",
            "-DENT_GETENTROPY_UNISTD", //pkg_ent
        });
    }

    if (t.os.tag == .freebsd) {
        try urbit_flags.appendSlice(&.{
            "-DU3_OS_bsd=1",
            "-DENT_GETENTROPY_UNISTD", //pkg_ent
        });
    }

    if (t.os.tag == .windows) {
        try urbit_flags.appendSlice(&.{
            "-DU3_OS_windows=1",
            "-DWIN32_LEAN_AND_MEAN",
            "-D_FILE_OFFSET_BITS=64", // off_t is 32 bits without it
            "-DENT_GETENTROPY_BCRYPTGENRANDOM", // pkg_ent
            "-DO_CLOEXEC=0",
            "-DH2O_NO_UNIX_SOCKETS",
            "-DH2O_NO_HTTP3",
            "-DH2O_NO_REDIS",
            "-DH2O_NO_MEMCACHED",
            "-DCURL_STATICLIB",
        });
    }

    //
    // Dependencies
    //

    const copts: []const []const u8 = urbit_flags.items;

    const pkg_c3 = b.dependency("pkg_c3", .{
        .target = target,
        .optimize = optimize,
        .copt = copts,
        .no_lto = cfg.no_lto,
    });

    const pkg_ent = b.dependency("pkg_ent", .{
        .target = target,
        .optimize = optimize,
        .copt = copts,
        .no_lto = cfg.no_lto,
    });

    const pkg_ur = b.dependency("pkg_ur", .{
        .target = target,
        .optimize = optimize,
        .copt = copts,
        .no_lto = cfg.no_lto,
    });

    const pkg_noun = b.dependency("pkg_noun", .{
        .target = target,
        .optimize = optimize,
        .copt = copts,
        .no_lto = cfg.no_lto,
    });

    const pkg_vere = b.dependency("pkg_vere", .{
        .target = target,
        .optimize = optimize,
        .copt = copts,
        .pace = cfg.pace,
        .version = cfg.version,
        .vere64 = cfg.vere64,
        .no_lto = cfg.no_lto,
    });

    const curl = b.dependency("curl", .{
        .target = target,
        .optimize = optimize,
        .no_lto = cfg.no_lto,
    });

    const gmp = b.dependency("gmp", .{
        .target = target,
        .optimize = optimize,
        .no_lto = cfg.no_lto,
    });

    const h2o = b.dependency("h2o", .{
        .target = target,
        .optimize = optimize,
        .no_lto = cfg.no_lto,
    });

    const libuv = b.dependency("libuv", .{
        .target = target,
        .optimize = optimize,
        .no_lto = cfg.no_lto,
    });

    const lmdb = b.dependency("lmdb", .{
        .target = target,
        .optimize = optimize,
        .no_lto = cfg.no_lto,
    });

    const natpmp = b.dependency("natpmp", .{
        .target = target,
        .optimize = optimize,
        .no_lto = cfg.no_lto,
    });

    const openssl = b.dependency("openssl", .{
        .target = target,
        .optimize = optimize,
        .no_lto = cfg.no_lto,
    });

    const sigsegv = b.dependency("sigsegv", .{
        .target = target,
        .optimize = optimize,
        .no_lto = cfg.no_lto,
    });

    const urcrypt = b.dependency("urcrypt", .{
        .target = target,
        .optimize = optimize,
        .no_lto = cfg.no_lto,
    });

    const whereami = b.dependency("whereami", .{
        .target = target,
        .optimize = optimize,
        .no_lto = cfg.no_lto,
    });

    const zlib = b.dependency("zlib", .{
        .target = target,
        .optimize = optimize,
    });

    const wasm3 = b.dependency("wasm3", .{
        .target = target,
        .optimize = optimize,
        .no_lto = cfg.no_lto,
    });

    const tracy = if (cfg.tracy_enable) b.dependency("tracy", .{
        .target = target,
        .optimize = optimize,
        .no_lto = cfg.no_lto,
    }) else null;

    //
    // Build Artifact
    //

    const urbit = b.addExecutable(.{ .name = cfg.binary_name, .root_module = b.createModule(.{
        .target = target,
        .optimize = optimize,
    }) });

    urbit.lto = if (optimize != .Debug and !cfg.no_lto) .full else null;

    //  on windows machine code runs on the stack of its thread, and nock
    //  goes as deep as that is: the room is asked for here, and found by
    //  the system as it is used
    //
    if (t.os.tag == .windows) {
        urbit.stack_size = if (cfg.ska_jit) 1073741824 else 67108864;
    } else {
        urbit.stack_size = 0;
    }

    if (t.os.tag == .windows) {
        urbit.linkSystemLibrary("ws2_32"); // WSA*, socket, htons, inet_*, gethostbyname, etc.
        urbit.linkSystemLibrary("api-ms-win-core-memory-l1-1-6"); // VirtualAlloc2, MapViewOfFile3
    }

    const target_query: std.Target.Query = .{
        .cpu_arch = t.cpu.arch,
        .os_tag = t.os.tag,
        .abi = t.abi,
        .os_version_min = .none,
        .os_version_max = .none,
    };
    const target_output = b.addInstallArtifact(urbit, .{
        .dest_dir = .{
            .override = .{
                .custom = try target_query.zigTriple(b.allocator),
            },
        },
    });
    b.getInstallStep().dependOn(&target_output.step);

    if (target.result.os.tag.isDarwin() and !target.query.isNative()) {
        const macos_sdk = b.lazyDependency("macos_sdk", .{
            .target = target,
            .optimize = optimize,
        });
        if (macos_sdk != null) {
            urbit.addSystemIncludePath(macos_sdk.?.path("usr/include"));
            urbit.addLibraryPath(macos_sdk.?.path("usr/lib"));
            urbit.addFrameworkPath(macos_sdk.?.path("System/Library/Frameworks"));
        }
    }

    urbit.linkLibC();

    urbit.linkLibrary(pkg_vere.artifact("vere"));
    urbit.linkLibrary(pkg_noun.artifact("noun"));
    if (!cfg.vere64) {
        const pkg_past = b.dependency("pkg_past", .{
            .target = target,
            .optimize = optimize,
            .copt = copts,
            .vere64 = cfg.vere64,
            .no_lto = cfg.no_lto,
        });
        urbit.linkLibrary(pkg_past.artifact("past"));
    }
    urbit.linkLibrary(pkg_c3.artifact("c3"));
    urbit.linkLibrary(pkg_ur.artifact("ur"));

    urbit.linkLibrary(gmp.artifact("gmp"));

    urbit.linkLibrary(h2o.artifact("h2o"));
    urbit.linkLibrary(curl.artifact("curl"));
    urbit.linkLibrary(libuv.artifact("libuv"));
    urbit.linkLibrary(lmdb.artifact("lmdb"));
    urbit.linkLibrary(openssl.artifact("ssl"));
    if (t.os.tag != .windows)
        urbit.linkLibrary(sigsegv.artifact("sigsegv"));
    urbit.linkLibrary(urcrypt.artifact("urcrypt"));
    urbit.linkLibrary(whereami.artifact("whereami"));
    urbit.linkLibrary(wasm3.artifact("wasm3"));

    if (cfg.tracy_enable) {
        urbit.linkLibrary(tracy.?.artifact("tracy"));
        urbit.addIncludePath(tracy.?.path(""));
    }

    if (t.os.tag.isDarwin()) {
        // Requires llvm@18 homebrew installation
        if (cfg.asan or cfg.ubsan)
            urbit.addLibraryPath(.{
                .cwd_relative = "/opt/homebrew/opt/llvm@18/lib/clang/18/lib/darwin",
            });
        if (cfg.asan) urbit.linkSystemLibrary("clang_rt.asan_osx_dynamic");
        if (cfg.ubsan) urbit.linkSystemLibrary("clang_rt.ubsan_osx_dynamic");
    }

    if (t.os.tag == .linux) {
        // Requires llvm-18 and clang-18 installation
        if (cfg.asan or cfg.ubsan)
            urbit.addLibraryPath(.{
                .cwd_relative = "/usr/lib/clang/18/lib/linux",
            });
        if (t.cpu.arch == .x86_64) {
            if (cfg.asan) urbit.linkSystemLibrary("clang_rt.asan-x86_64");
            if (cfg.ubsan)
                urbit.linkSystemLibrary("clang_rt.ubsan_standalone-x86_64");
        }
        if (t.cpu.arch == .aarch64) {
            if (cfg.asan) urbit.linkSystemLibrary("clang_rt.asan-aarch64");
            if (cfg.ubsan)
                urbit.linkSystemLibrary("clang_rt.ubsan_standalone-aarch64");
        }
    }

    urbit.addCSourceFiles(.{
        .root = b.path("pkg/vere"),
        .files = &.{
            "main.c",
        },
        .flags = urbit_flags.items,
    });

    // CI needs generated version.h so we install libvere as a quick fix
    const vere_install = b.addInstallArtifact(pkg_vere.artifact("vere"), .{});
    b.getInstallStep().dependOn(&vere_install.step);

    if (cfg.gen_cdb) {
        const cdb_gen = CdbGenStep.create(b, cdb_dir, "compile_commands.json");
        const current_install = b.getInstallStep();
        cdb_gen.step.dependOn(current_install);
        b.default_step = &cdb_gen.step;
    }

    //
    // Tests
    //

    if (cfg.include_test_steps) {
        const noun_test_deps = &.{
            pkg_noun.artifact("noun"),
            pkg_c3.artifact("c3"),
            gmp.artifact("gmp"),
        };
        const vere_test_deps = &.{
            pkg_vere.artifact("vere"),
            pkg_noun.artifact("noun"),
            pkg_ur.artifact("ur"),
            pkg_ent.artifact("ent"),
            pkg_c3.artifact("c3"),
            gmp.artifact("gmp"),
            libuv.artifact("libuv"),
            lmdb.artifact("lmdb"),
            natpmp.artifact("natpmp"),
            zlib.artifact("z"),
        };
        const tests = [_]struct {
            name: []const u8,
            file: []const u8,
            deps: []const *std.Build.Step.Compile,
            //  windows-only tests: the behaviour under test is win32's
            win: bool = false,
            //  posix-only tests: mkdtemp/nftw and /tmp, which mingw lacks
            nix: bool = false,
        }{
            // pkg_ur
            .{
                .name = "ur-test",
                .file = "pkg/ur/tests.c",
                .deps = &.{pkg_ur.artifact("ur")},
            },
            // pkg_ent
            .{
                .name = "ent-test",
                .file = "pkg/ent/tests.c",
                .deps = &.{pkg_ent.artifact("ent")},
            },
            // pkg_noun
            .{
                .name = "palloc-test",
                .file = "pkg/noun/palloc_tests.c",
                .deps = noun_test_deps,
            },
            .{
                .name = "equality-test",
                .file = "pkg/noun/equality_tests.c",
                .deps = noun_test_deps,
            },
            .{
                .name = "events-test",
                .file = "pkg/noun/events_tests.c",
                .deps = noun_test_deps,
                .nix = true,
            },
            .{
                .name = "hashtable-test",
                .file = "pkg/noun/hashtable_tests.c",
                .deps = noun_test_deps,
            },
            .{
                .name = "hamt-test",
                .file = "pkg/vere/hamt_test.c",
                .deps = vere_test_deps,
            },
            .{
                .name = "jets-test",
                .file = "pkg/noun/jets_tests.c",
                .deps = noun_test_deps,
            },
            .{
                .name = "nock-test",
                .file = "pkg/noun/nock_tests.c",
                .deps = noun_test_deps,
            },
            .{
                .name = "bytestream-test",
                .file = "pkg/noun/bytestream_tests.c",
                .deps = noun_test_deps,
            },
            .{
                .name = "retrieve-test",
                .file = "pkg/noun/retrieve_tests.c",
                .deps = noun_test_deps,
            },
            .{
                .name = "serial-test",
                .file = "pkg/noun/serial_tests.c",
                //  the cue from a font needs ur's streams
                .deps = &.{
                    pkg_noun.artifact("noun"),
                    pkg_ur.artifact("ur"),
                    pkg_c3.artifact("c3"),
                    gmp.artifact("gmp"),
                },
            },
            // pkg_vere
            .{
                .name = "ames-test",
                .file = "pkg/vere/ames_tests.c",
                .deps = vere_test_deps,
            },
            .{
                .name = "mesa-test",
                .file = "pkg/vere/mesa_tests.c",
                .deps = vere_test_deps,
            },
            .{
                .name = "boot-test",
                .file = "pkg/vere/boot_tests.c",
                .deps = vere_test_deps,
            },
            .{
                .name = "nock-compile-test",
                .file = "pkg/vere/nock_compile_tests.c",
                .deps = vere_test_deps,
            },
            .{
                .name = "migrate-test",
                .file = "pkg/vere/migrate_tests.c",
                .deps = vere_test_deps,
                .nix = true,
            },
            .{
                .name = "newt-test",
                .file = "pkg/vere/newt_tests.c",
                .deps = vere_test_deps,
            },
            .{
                .name = "mars-test",
                .file = "pkg/vere/mars_tests.c",
                .deps = vere_test_deps,
            },
            .{
                .name = "vere-noun-test",
                .file = "pkg/vere/noun_tests.c",
                .deps = vere_test_deps,
            },
            .{
                .name = "unix-test",
                .file = "pkg/vere/unix_tests.c",
                .deps = vere_test_deps,
            },
            .{
                .name = "benchmarks",
                .file = "pkg/vere/benchmarks.c",
                .deps = vere_test_deps,
            },
            .{
                .name = "soft-test",
                .file = "pkg/vere/soft_tests.c",
                .deps = vere_test_deps,
            },
            .{
                .name = "jet-diff-test",
                .file = "pkg/vere/jet_diff_tests.c",
                .deps = vere_test_deps,
            },
            .{
                .name = "pact-test",
                .file = "pkg/vere/io/mesa/pact_test.c",
                .deps = vere_test_deps,
            },
            .{
                .name = "tracy-test",
                .file = "pkg/vere/tracy_test.c",
                .deps = vere_test_deps,
            },
            .{
                .name = "wloom-test",
                .file = "pkg/noun/wloom_tests.c",
                .deps = noun_test_deps,
                .win = true,
            },
        };

        //  every test's executable, installed and not run: ci builds
        //  them in one job and runs the files themselves, here or on
        //  another machine (the windows ones are cross-compiled).
        //
        const test_bins = b.step("test-bins", "Build & install every test, without running any");

        for (tests) |tst| {
            if (tst.win and t.os.tag != .windows) continue;
            if (tst.nix and t.os.tag == .windows) continue;

            const test_step =
                b.step(tst.name, b.fmt("Build & run: {s}", .{tst.file}));
            const test_exe = b.addExecutable(.{ .name = tst.name, .root_module = b.createModule(.{
                .target = target,
                .optimize = optimize,
            }) });

            if (t.os.tag.isDarwin() and !target.query.isNative()) {
                const macos_sdk = b.lazyDependency("macos_sdk", .{
                    .target = target,
                    .optimize = optimize,
                });
                if (macos_sdk != null) {
                    test_exe.addSystemIncludePath(macos_sdk.?.path("usr/include"));
                    test_exe.addLibraryPath(macos_sdk.?.path("usr/lib"));
                    test_exe.addFrameworkPath(macos_sdk.?.path("System/Library/Frameworks"));
                }
            }

            if (t.os.tag == .windows) {
                test_exe.linkSystemLibrary("ws2_32");
            }

            if (t.os.tag.isDarwin()) {
                // Requires llvm@18 homebrew installation
                if (cfg.asan or cfg.ubsan)
                    test_exe.addLibraryPath(.{
                        .cwd_relative = "/opt/homebrew/opt/llvm@18/lib/clang/18/lib/darwin",
                    });
                if (cfg.asan) test_exe.linkSystemLibrary("clang_rt.asan_osx_dynamic");
                if (cfg.ubsan) test_exe.linkSystemLibrary("clang_rt.ubsan_osx_dynamic");
            }

            test_exe.stack_size = if (t.os.tag == .windows)
                (if (cfg.ska_jit) 1073741824 else 67108864)
            else
                0;
            test_exe.linkLibC();
            for (tst.deps) |dep| {
                test_exe.linkLibrary(dep);
            }
            //  events-test #includes events.c, which #includes "murmur3.h".
            //  the noun artifact already links murmur3, but the header isn't
            //  on the test's compile include path — add it explicitly.
            //
            if (std.mem.eql(u8, tst.name, "events-test")) {
                test_exe.addIncludePath(b.path("ext/murmur3/vendor"));
            }
            if (cfg.tracy_enable) {
                test_exe.linkLibrary(tracy.?.artifact("tracy"));
                test_exe.addIncludePath(tracy.?.path(""));
            }
            test_exe.addCSourceFiles(.{
                .files = &.{tst.file},
                .flags = urbit_flags.items,
            });
            const exe_install = b.addInstallArtifact(test_exe, .{});
            const run_unit_tests = b.addRunArtifact(test_exe);
            if (t.os.tag.isDarwin() and (cfg.asan or cfg.ubsan)) {
                //  disable libmalloc warnings
                run_unit_tests.setEnvironmentVariable("MallocNanoZone", "0");
            }
            run_unit_tests.skip_foreign_checks = true;
            test_step.dependOn(&run_unit_tests.step);
            test_step.dependOn(&exe_install.step);
            test_bins.dependOn(&exe_install.step);
        }
    }
}
