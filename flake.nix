# SPDX-License-Identifier: MIT
# Copyright (c) 2026 oknyshuk

{
  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixpkgs-unstable";
    rust-overlay = {
      url = "github:oxalica/rust-overlay";
      inputs.nixpkgs.follows = "nixpkgs";
    };
  };

  outputs =
    { nixpkgs, rust-overlay, ... }:
    let
      inherit (nixpkgs) lib;

      system = "x86_64-linux";
      pkgs = import nixpkgs {
        inherit system;
        overlays = [ rust-overlay.overlays.default ];
      };

      gccVersion = "17.0.0";
      gccCommon = "${pkgs.path}/pkgs/development/compilers/gcc/common";
      gccLibs = with pkgs; [
        gmp
        mpfr
        libmpc
        isl
        zlib
      ];

      gccUnwrapped =
        pkgs.callPackage "${gccCommon}/builder.nix"
          {
            enableMultilib = false;
            targetConfig = null;
            hostIsTarget = true;
            dejagnu = pkgs.dejagnu;
          }
          {
            pname = "gcc";
            version = gccVersion;
            src = pkgs.fetchgit {
              url = "https://github.com/rust-lang/gcc";
              rev = "b2c0b1740db2e3b574f99f3bea161257a3eb15d5";
              hash = "sha256-2yuxFFZWIGm4jhWYNJoeGXGD/MQVe9wG04Q0b6ctFkU=";
            };

            patches = [
              (pkgs.fetchpatch {
                name = "gcc-pr128825.patch";
                url = "https://github.com/gcc-mirror/gcc/commit/ac8357f9f1289f6b5828b2eb81ced394646f4af3.patch";
                hash = "sha256-gYgDo77/UHK7fHqF+UiHFLRg1+FaUaRTdGSp1xtPpWc=";
              })
            ];

            staticCompiler = false;
            noSysDirs = true;
            withoutTargetLibc = false;
            crossMingw = false;
            targetConfig = null;
            enableShared = true;
            enableMultilib = false;

            outputs = [
              "out"
              "man"
              "info"
            ];
            setOutputFlags = false;
            dontDisableStatic = true;
            hardeningDisable = [
              "format"
              "stackclashprotection"
            ];
            strictDeps = true;
            enableParallelBuilding = true;
            enableParallelInstalling = false;
            configurePlatforms = [
              "build"
              "host"
              "target"
            ];

            depsBuildBuild = [ pkgs.stdenv.cc ];
            depsBuildTarget = [
              pkgs.stdenv.cc.bintools
              pkgs.patchelf
            ];
            buildInputs = gccLibs ++ [
              pkgs.libxcrypt
              pkgs.stdenv.cc.bintools
            ];
            nativeBuildInputs = with pkgs; [
              bison
              flex
              texinfo
              which
              gettext
              perl
            ];

            configureFlags = [
              "--enable-languages=c,c++,jit"
              "--enable-host-shared"
              "--disable-libcc1"
              "--enable-default-pie"
              "--disable-bootstrap"
              "--disable-multilib"
              "--disable-nls"
              "--disable-libstdcxx-pch"
              "--without-included-gettext"
              "--with-system-zlib"
              "--with-native-system-header-dir=${lib.getDev pkgs.stdenv.cc.libc}/include"
            ];

            preConfigure = ''
              ln -sf ${pkgs.libxcrypt}/include/crypt.h libsanitizer/sanitizer_common/crypt.h
            '';

            env = {
              NIX_NO_SELF_RPATH = true;
              CPATH = lib.makeSearchPathOutput "dev" "include" gccLibs;
              LIBRARY_PATH = lib.makeLibraryPath gccLibs;
            };
          };

      gcc = pkgs.wrapCC gccUnwrapped;

      ltoTools = pkgs.runCommand "gcc-lto-tools" { } ''
        mkdir -p $out/bin
        ln -s ${gccUnwrapped}/bin/gcc-ar $out/bin/gcc-ar
        ln -s ${gccUnwrapped}/bin/gcc-ranlib $out/bin/gcc-ranlib
      '';

      rustNightly = "2026-12-07";
      rustc = pkgs.rust-bin.nightly.${rustNightly}.minimal.override {
        extensions = [
          "rust-src"
          "rustc-dev"
          "clippy"
          "rustfmt"
        ];
      };

      cgSrc = pkgs.fetchgit {
        url = "https://github.com/rust-lang/rustc_codegen_gcc";
        rev = "9543a12abd9628054edd9bf99cf4b928b08301b6";
        hash = "sha256-KHLx83ldKpY5nb1tIIVNWw6XgakwlGDMOARUHEKgKNg=";
      };

      cg =
        (pkgs.makeRustPlatform {
          rustc = rustc;
          cargo = rustc;
        }).buildRustPackage
          {
            pname = "rustc_codegen_gcc";
            version = "unstable-${rustNightly}";
            src = cgSrc;
            patches = [
              # https://github.com/rust-lang/rustc_codegen_gcc/pull/1064
              (pkgs.fetchpatch {
                name = "cg-opaque-data-pointers.patch";
                url = "https://github.com/oknyshuk/rustc_codegen_gcc/commit/cfeb6dc9276458c3500d8ff159d581a60f8eb3e0.patch";
                hash = "sha256-NBeWS9F8fWzPdYKwuMBWXK5RpD/TEhb7U+H2EEQQgz8=";
              })
              # https://github.com/rust-lang/rustc_codegen_gcc/pull/1065
              (pkgs.fetchpatch {
                name = "cg-c-abi-struct-casts.patch";
                url = "https://github.com/oknyshuk/rustc_codegen_gcc/commit/82ff7c5981a66e777f07bad5a7e157309a553e35.patch";
                hash = "sha256-yKugY2jA8zGyu1IpprvOX/rHiH1sd5oUtcxShevp3U4=";
              })
              # https://github.com/rust-lang/rustc_codegen_gcc/pull/1066
              (pkgs.fetchpatch {
                name = "cg-skip-empty-padding.patch";
                url = "https://github.com/oknyshuk/rustc_codegen_gcc/commit/b5b2d32500350b0f14e37603c519f9350d837d1c.patch";
                hash = "sha256-SNBpZ2Ur7mJ9xgO/Yp/YfOW42s8WH3T5IMzv5FamZSA=";
              })
              # https://github.com/rust-lang/rustc_codegen_gcc/pull/1068
              (pkgs.fetchpatch {
                name = "cg-gcc-fcx-method.patch";
                url = "https://github.com/oknyshuk/rustc_codegen_gcc/commit/fa70db2235dfba5dda8e97b3793e89651830926a.patch";
                hash = "sha256-jkq/P23XbV1MRJ5pRGtQQmQfcIaVQFu49MLqGMAK00k=";
              })
            ];
            cargoLock.lockFile = "${cgSrc}/Cargo.lock";
            doCheck = false;
            auditable = false;
            installPhase = ''
              runHook preInstall
              mkdir -p "$out/lib"
              find target -path '*/release/librustc_codegen_gcc.so' -exec install -m755 {} "$out/lib/" \;
              runHook postInstall
            '';
          };

      rustcGcc = pkgs.writeShellScriptBin "rustc" ''
        export CG_GCCJIT_LIBRARY_PATH="${gccUnwrapped}/lib/libgccjit.so"
        exec "${rustc}/bin/rustc" -Zcodegen-backend="${cg}/lib/librustc_codegen_gcc.so" "$@"
      '';

      toolchain = [
        gcc
        ltoTools
        (lib.hiPrio rustcGcc)
        rustc
        pkgs.mold
      ];

      buildInputs = with pkgs; [
        sdl3
        freetype
      ];

      ks = pkgs.stdenvNoCC.mkDerivation {
        pname = "ks";
        version = "0.1.0";
        src = ./src;
        cargoDeps = pkgs.rustPlatform.importCargoLock { lockFile = ./src/Cargo.lock; };
        CMAKE_GENERATOR = "Ninja";
        depsBuildBuild = [ gcc ];
        nativeBuildInputs =
          (with pkgs; [
            cmake
            ninja
            pkg-config
            glslang
            rustPlatform.cargoSetupHook
            cxx-rs
          ])
          ++ toolchain;
        inherit buildInputs;
      };

      rustSrc = lib.fileset.toSource {
        root = ./src;
        fileset = lib.fileset.unions [
          ./src/Cargo.lock
          ./src/rustfmt.toml
          ./src/clippy.toml
          (lib.fileset.fileFilter (f: f.hasExt "rs" || f.name == "Cargo.toml") ./src)
        ];
      };

      rustCheck =
        name: command:
        pkgs.stdenvNoCC.mkDerivation {
          name = "ks-${name}";
          src = rustSrc;
          cargoDeps = pkgs.rustPlatform.importCargoLock { lockFile = ./src/Cargo.lock; };
          nativeBuildInputs = [ pkgs.rustPlatform.cargoSetupHook ] ++ toolchain;
          buildPhase = command;
          installPhase = "touch $out";
        };

      runtimePath = lib.makeLibraryPath [
        pkgs.vulkan-loader
        pkgs.mesa
      ];

      runtimeEnv = ''
        export LD_LIBRARY_PATH="${runtimePath}''${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
        export XDG_DATA_DIRS="${pkgs.mesa}/share''${XDG_DATA_DIRS:+:$XDG_DATA_DIRS}"
      '';

      ksApp = pkgs.writeShellScript "ks" ''
        set -euo pipefail
        dir="''${1:-game}"
        mkdir -p "$dir/bin"
        install -m755 ${ks}/srceng ${ks}/srcds "$dir/"
        ${runtimeEnv}
        cd "$dir"
        exec ./srceng "''${@:2}"
      '';
    in
    {
      packages.${system} = {
        default = ks;
        inherit
          ks
          gcc
          rustc
          cg
          ;
      };

      checks.${system} = lib.mapAttrs rustCheck {
        fmt = "cargo fmt --check";
        clippy = "cargo clippy --offline --workspace --all-targets -- -D warnings";
        test = "cargo test --offline --workspace";
      };

      apps.${system} = {
        default = {
          type = "app";
          program = toString ksApp;
        };

        setup = {
          type = "app";
          program = toString (
            pkgs.writeShellScript "ks-setup" ''
              set -euo pipefail
              dir="''${1:-game}"
              mkdir -p "$dir"
              ${pkgs.depotdownloader}/bin/DepotDownloader \
                -app 730 -depot 731 \
                -manifest 7043469183016184477 \
                -max-downloads 16 \
                -validate -dir "$dir"
              echo 730 > "$dir/steam_appid.txt"
            ''
          );
        };
      };

      devShells.${system}.default = pkgs.mkShellNoCC {
        name = "ks-dev";
        inputsFrom = [ ks ];
        depsBuildBuild = [ gcc ];
        shellHook = ''
          export CMAKE_GENERATOR=Ninja
          ${runtimeEnv}
        '';
      };
    };
}
