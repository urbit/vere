const std = @import("std");

pub fn build(b: *std.Build) !void {
    const target = b.standardTargetOptions(.{});
    const optimize = b.standardOptimizeOption(.{});
    const t = target.result;

    const copts: []const []const u8 =
        b.option([]const []const u8, "copt", "") orelse &.{};
    const pace = b.option([]const u8, "pace", "") orelse "live";
    // @panic("Missing required option: pace");
    const version = b.option([]const u8, "version", "") orelse "3.5";
    // @panic("Missing required option: version");
    const vere64 = b.option(bool, "vere64", "") orelse false;

    const pkg_vere = b.addLibrary(.{ .name = "vere", .root_module = b.createModule(.{ .target = target, .optimize = optimize }) });
    const no_lto = b.option(bool, "no_lto", "") orelse blk: {
        std.debug.print("{s}: 'no_lto' option not found\n",
        .{std.fs.path.basename(b.build_root.path.?)});
        break :blk target.result.os.tag == .macos;
    };
    pkg_vere.lto = if (optimize != .Debug and !no_lto) .full else null;

    if (target.result.os.tag.isDarwin() and !target.query.isNative()) {
        const macos_sdk = b.lazyDependency("macos_sdk", .{
            .target = target,
            .optimize = optimize,
        });
        if (macos_sdk != null) {
            pkg_vere.addSystemIncludePath(macos_sdk.?.path("usr/include"));
            pkg_vere.addLibraryPath(macos_sdk.?.path("usr/lib"));
            pkg_vere.addFrameworkPath(macos_sdk.?.path("System/Library/Frameworks"));
        }
    }

    const pkg_c3 = b.dependency("pkg_c3", .{
        .target = target,
        .optimize = optimize,
        .copt = copts,
        .no_lto = no_lto,
    });

    const pkg_ent = b.dependency("pkg_ent", .{
        .target = target,
        .optimize = optimize,
        .copt = copts,
        .no_lto = no_lto,
    });

    const pkg_ur = b.dependency("pkg_ur", .{
        .target = target,
        .optimize = optimize,
        .copt = copts,
        .no_lto = no_lto,
    });

    const pkg_noun = b.dependency("pkg_noun", .{
        .target = target,
        .optimize = optimize,
        .copt = copts,
        .no_lto = no_lto,
    });

    const avahi = b.dependency("avahi", .{
        .target = target,
        .optimize = optimize,
        .no_lto = no_lto,
    });

    const curl = b.dependency("curl", .{
        .target = target,
        .optimize = optimize,
        .no_lto = no_lto,
    });

    const gmp = b.dependency("gmp", .{
        .target = target,
        .optimize = optimize,
        .no_lto = no_lto,
    });

    const h2o = b.dependency("h2o", .{
        .target = target,
        .optimize = optimize,
        .no_lto = no_lto,
    });

    const libuv = b.dependency("libuv", .{
        .target = target,
        .optimize = optimize,
        .no_lto = no_lto,
    });

    const lmdb = b.dependency("lmdb", .{
        .target = target,
        .optimize = optimize,
        .no_lto = no_lto,
    });

    const natpmp = b.dependency("natpmp", .{
        .target = target,
        .optimize = optimize,
        .no_lto = no_lto,
    });

    const pdjson = b.dependency("pdjson", .{
        .target = target,
        .optimize = optimize,
        .no_lto = no_lto,
    });

    const openssl = b.dependency("openssl", .{
        .target = target,
        .optimize = optimize,
        .no_lto = no_lto,
    });

    const urcrypt = b.dependency("urcrypt", .{
        .target = target,
        .optimize = optimize,
        .no_lto = no_lto,
    });

    const zlib = b.dependency("zlib", .{
        .target = target,
        .optimize = optimize,
    });

    const pace_h = b.addWriteFile("pace.h", blk: {
        var output = std.array_list.Managed(u8).init(b.allocator);
        defer output.deinit();

        try output.appendSlice(b.fmt(
            \\#ifndef URBIT_PACE_H
            \\#define URBIT_PACE_H
            \\#define U3_VERE_PACE "{s}"
            \\#endif
            \\
        , .{pace}));

        break :blk try output.toOwnedSlice();
    });

    const version_h = b.addWriteFile("version.h", blk: {
        var output = std.array_list.Managed(u8).init(b.allocator);
        defer output.deinit();

        try output.appendSlice(b.fmt(
            \\#ifndef URBIT_VERSION_H
            \\#define URBIT_VERSION_H
            \\#define URBIT_VERSION "{s}"
            \\#endif
            \\
        , .{version}));

        break :blk try output.toOwnedSlice();
    });

    pkg_vere.addIncludePath(pace_h.getDirectory());
    pkg_vere.addIncludePath(version_h.getDirectory());
    pkg_vere.addIncludePath(b.path(""));
    pkg_vere.addIncludePath(b.path("ivory"));
    pkg_vere.addIncludePath(b.path("ca_bundle"));

    if (t.os.tag == .linux or t.os.tag == .freebsd) {
        pkg_vere.linkLibrary(avahi.artifact("dns-sd"));
    }
    pkg_vere.linkLibrary(natpmp.artifact("natpmp"));
    pkg_vere.linkLibrary(curl.artifact("curl"));

    pkg_vere.linkLibrary(gmp.artifact("gmp"));

    pkg_vere.linkLibrary(h2o.artifact("h2o"));
    pkg_vere.linkLibrary(libuv.artifact("libuv"));
    pkg_vere.linkLibrary(lmdb.artifact("lmdb"));
    pkg_vere.linkLibrary(openssl.artifact("ssl"));
    pkg_vere.linkLibrary(openssl.artifact("crypto"));
    pkg_vere.linkLibrary(pdjson.artifact("pdjson"));
    pkg_vere.linkLibrary(urcrypt.artifact("urcrypt"));
    pkg_vere.linkLibrary(zlib.artifact("z"));
    pkg_vere.linkLibrary(pkg_c3.artifact("c3"));
    pkg_vere.linkLibrary(pkg_ent.artifact("ent"));
    pkg_vere.linkLibrary(pkg_ur.artifact("ur"));
    pkg_vere.linkLibrary(pkg_noun.artifact("noun"));
    if (!vere64) {
        const pkg_past = b.dependency("pkg_past", .{
            .target = target,
            .optimize = optimize,
            .copt = copts,
            .vere64 = vere64,
            .no_lto = no_lto,
        });
        pkg_vere.linkLibrary(pkg_past.artifact("past"));
    }
    pkg_vere.linkLibC();

    var files = std.array_list.Managed([]const u8).init(b.allocator);
    defer files.deinit();
    try files.appendSlice(&c_source_files);
    if (t.os.tag == .macos) {
        try files.appendSlice(&.{
            "platform/darwin/daemon.c",
            "platform/darwin/ptty.c",
            "platform/darwin/mach.c",
        });
    }
    if (t.os.tag == .linux or t.os.tag == .freebsd) {
        try files.appendSlice(&.{
            "platform/linux/daemon.c",
            "platform/linux/ptty.c",
        });
    }

    if (t.os.tag == .windows) {
        pkg_vere.addIncludePath(b.path("platform/windows"));
        try files.appendSlice(&.{
            "platform/windows/ptty.c",
            "platform/windows/ctrlc.c",
            "platform/windows/daemon.c",
        });
    }

    var flags = std.array_list.Managed([]const u8).init(b.allocator);
    defer flags.deinit();
    try flags.appendSlice(&.{
        "-std=gnu23",
    });
    try flags.appendSlice(copts);

    pkg_vere.addCSourceFiles(.{
        .root = b.path(""),
        .files = files.items,
        .flags = flags.items,
    });

    for (install_headers) |h| pkg_vere.installHeader(b.path(h), h);
    pkg_vere.installHeader(b.path("ivory/ivory.h"), "ivory.h");
    pkg_vere.installHeader(b.path("ca_bundle/ca_bundle.h"), "ca_bundle.h");
    pkg_vere.installHeader(pace_h.getDirectory().path(b, "pace.h"), "pace.h");
    pkg_vere.installHeader(version_h.getDirectory().path(b, "version.h"), "version.h");

    b.installArtifact(pkg_vere);
}

const c_source_files = [_][]const u8{
    "auto.c",
    "blob/bao.c",
    "blob/store.c",
    "blob/wire.c",
    "ca_bundle/ca_bundle.c",
    "dawn.c",
    "db/lmdb.c",
    "disk.c",
    "foil.c",
    "io/ames.c",
    "io/ames/stun.c",
    "io/behn.c",
    "io/bwire.c",
    "io/bwire_http.c",
    "io/conn.c",
    "io/cttp.c",
    "io/fore.c",
    "io/hind.c",
    "io/http.c",
    "io/lick.c",
    "io/lss.c",
    "io/mesa.c",
    "io/mesa/bitset.c",
    "io/mesa/pact.c",
    "io/term.c",
    "io/unix.c",
    "ivory/ivory.c",
    "king.c",
    "lord.c",
    "mars.c",
    "mdns.c",
    "melt.c",
    "newt.c",
    "pier.c",
    "ward.c",
};

const install_headers = [_][]const u8{
    "db/lmdb.h",
    "dns_sd.h",
    "io/ames/stun.h",
    "io/lss.h",
    "io/mesa/bitset.h",
    "io/mesa/mesa.h",
    "io/serial.h",
    "arena.h",
    "blob.h",
    "blob/bao.h",
    "blob/wire.h",
    "mars.h",
    "mdns.h",
    "vere.h",
};
