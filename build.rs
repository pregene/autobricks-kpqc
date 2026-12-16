use std::fs;
use std::path::Path;
use std::{env, path::PathBuf};

const FIPS202_SYMBOLS: &[&str] = &[
    "KeccakF1600_StatePermute",
    "KeccakF_RoundConstants",
    "sha3_256",
    "sha3_256_inc_absorb",
    "sha3_256_inc_ctx_clone",
    "sha3_256_inc_ctx_release",
    "sha3_256_inc_finalize",
    "sha3_256_inc_init",
    "sha3_384",
    "sha3_384_inc_absorb",
    "sha3_384_inc_ctx_clone",
    "sha3_384_inc_ctx_release",
    "sha3_384_inc_finalize",
    "sha3_384_inc_init",
    "sha3_512",
    "sha3_512_inc_absorb",
    "sha3_512_inc_ctx_clone",
    "sha3_512_inc_ctx_release",
    "sha3_512_inc_finalize",
    "sha3_512_inc_init",
    "shake128",
    "shake128_absorb",
    "shake128_absorb_once",
    "shake128_ctx_clone",
    "shake128_ctx_release",
    "shake128_finalize",
    "shake128_inc_absorb",
    "shake128_inc_ctx_clone",
    "shake128_inc_ctx_release",
    "shake128_inc_finalize",
    "shake128_inc_init",
    "shake128_inc_squeeze",
    "shake128_init",
    "shake128_squeeze",
    "shake128_squeezeblocks",
    "shake256",
    "shake256_absorb",
    "shake256_absorb_once",
    "shake256_ctx_clone",
    "shake256_ctx_release",
    "shake256_finalize",
    "shake256_inc_absorb",
    "shake256_inc_ctx_clone",
    "shake256_inc_ctx_release",
    "shake256_inc_finalize",
    "shake256_inc_init",
    "shake256_inc_squeeze",
    "shake256_init",
    "shake256_squeeze",
    "shake256_squeezeblocks",
];

fn base_build(prefix: &str) -> cc::Build {
    let mut build = cc::Build::new();
    build
        .std("c11")
        .flag_if_supported("-fPIC")
        .flag_if_supported("-fvisibility=hidden")
        .warnings(true)
        .warnings_into_errors(true)
        .include("src/native");
    for symbol in FIPS202_SYMBOLS {
        build.define(symbol, Some(format!("kpqc_{prefix}_{symbol}").as_str()));
    }
    build
}

fn add_files(build: &mut cc::Build, root: &str, files: &[&str]) {
    for file in files {
        let path = Path::new(root).join(file);
        println!("cargo:rerun-if-changed={}", path.display());
        build.file(path);
    }
}

fn emit_rerun_tree(path: &Path) {
    println!("cargo:rerun-if-changed={}", path.display());
    if !path.is_dir() {
        return;
    }
    let entries = fs::read_dir(path).expect("tracked source directory must be readable");
    for entry in entries {
        let entry = entry.expect("tracked source entry must be readable");
        emit_rerun_tree(&entry.path());
    }
}

fn rename_wrapper(build: &mut cc::Build, family: &str, profile: &str, functions: &[&str]) {
    for function in functions {
        let original = format!("kpqc_{family}_{function}");
        let renamed = format!("kpqc_{family}_{profile}_{function}");
        build.define(&original, Some(renamed.as_str()));
    }
}

fn build_aimer(profile: &str) {
    let root = "vendor/aimer/Reference_Implementation";
    let field = if profile.starts_with("128") {
        "field128.c"
    } else if profile.starts_with("192") {
        "field192.c"
    } else {
        "field256.c"
    };
    let mut build = base_build(&format!("aimer_{profile}"));
    build.include(root).define("PARAMS", Some(profile)).define(
        "randombytes",
        Some(format!("kpqc_aimer_{profile}_randombytes").as_str()),
    );
    rename_wrapper(
        &mut build,
        "aimer",
        profile,
        &[
            "randombytes",
            "public_key_bytes",
            "private_key_bytes",
            "signature_bytes",
            "keypair",
            "sign",
            "verify",
        ],
    );
    for symbol in [
        "aes128_ctr",
        "aes128_ctr_keyexp",
        "aes128_ctx_release",
        "aes128_ecb",
        "aes128_ecb_keyexp",
        "aes192_ctr",
        "aes192_ctr_keyexp",
        "aes192_ctx_release",
        "aes192_ecb",
        "aes192_ecb_keyexp",
        "aes256_ctr",
        "aes256_ctr_keyexp",
        "aes256_ctx_release",
        "aes256_ecb",
        "aes256_ecb_keyexp",
    ] {
        build.define(
            symbol,
            Some(format!("kpqc_aimer_{profile}_{symbol}").as_str()),
        );
    }
    add_files(
        &mut build,
        root,
        &[
            "aim3.c",
            "field_common.c",
            field,
            "hash.c",
            "sign.c",
            "tree.c",
            "common/aes.c",
            "common/fips202.c",
        ],
    );
    build.file("src/native/aimer.c");
    build.compile(&format!("kpqc_aimer_{profile}"));
}

fn build_haetae(profile: &str, mode: &str) {
    let root = "vendor/haetae/reference_implementation";
    let mut build = base_build(&format!("haetae_{profile}"));
    build
        .include(Path::new(root).join("include"))
        .define("HAETAE_CONFIG_MODE", Some(mode))
        .define(
            "randombytes",
            Some(format!("kpqc_haetae_{profile}_randombytes").as_str()),
        );
    rename_wrapper(
        &mut build,
        "haetae",
        profile,
        &[
            "sign_context",
            "verify_context",
            "randombytes",
            "public_key_bytes",
            "private_key_bytes",
            "signature_bytes",
            "keypair",
            "sign",
            "verify",
        ],
    );
    for symbol in [
        "brv8",
        "fix_round",
        "hammingWeight_8",
        "polyfixfix_sub",
        "sample_gauss",
        "shake128_stream_init",
        "shake256_absorb_thrice",
        "shake256_absorb_twice",
        "shake256_stream_init",
        "start_cube",
        "start_times_threehalves",
    ] {
        build.define(
            symbol,
            Some(format!("kpqc_haetae_{profile}_{symbol}").as_str()),
        );
    }
    add_files(
        &mut build,
        root,
        &[
            "src/decompose.c",
            "src/encoding.c",
            "src/fft.c",
            "src/fips202.c",
            "src/fixpoint.c",
            "src/ntt.c",
            "src/packing.c",
            "src/poly.c",
            "src/polyfix.c",
            "src/polymat.c",
            "src/polyvec.c",
            "src/reduce.c",
            "src/sampler.c",
            "src/sign.c",
            "src/symmetric-shake.c",
        ],
    );
    build.file("src/native/haetae.c");
    build.compile(&format!("kpqc_haetae_{profile}"));
}

fn build_ntruplus(profile: &str) {
    let root = format!("vendor/ntruplus/NTRU+{profile}");
    let mut build = base_build(&format!("ntruplus_{profile}"));
    build
        .include(&root)
        .include(Path::new(&root).join("fips202"))
        .define(
            "randombytes",
            Some(format!("kpqc_ntruplus_{profile}_randombytes").as_str()),
        )
        .define(
            "crypto_kem_keypair",
            Some(format!("kpqc_ntruplus_{profile}_keypair_raw").as_str()),
        )
        .define(
            "crypto_kem_enc",
            Some(format!("kpqc_ntruplus_{profile}_enc_raw").as_str()),
        )
        .define(
            "crypto_kem_dec",
            Some(format!("kpqc_ntruplus_{profile}_dec_raw").as_str()),
        );
    rename_wrapper(
        &mut build,
        "ntruplus",
        profile,
        &[
            "randombytes",
            "public_key_bytes",
            "private_key_bytes",
            "ciphertext_bytes",
            "shared_secret_bytes",
            "keypair",
            "encapsulate",
            "decapsulate",
        ],
    );
    for symbol in [
        "baseinv",
        "basemul",
        "basemul_add",
        "hash_f",
        "hash_g",
        "hash_h",
        "invntt",
        "ntt",
        "poly_baseinv",
        "poly_basemul",
        "poly_basemul_add",
        "poly_cbd1",
        "poly_crepmod3",
        "poly_frombytes",
        "poly_invntt",
        "poly_ntt",
        "poly_sotp_decode",
        "poly_sotp_encode",
        "poly_sub",
        "poly_tobytes",
        "poly_triple",
        "zetas",
    ] {
        build.define(
            symbol,
            Some(format!("kpqc_ntruplus_{profile}_{symbol}").as_str()),
        );
    }
    add_files(
        &mut build,
        &root,
        &[
            "kem.c",
            "poly.c",
            "ntt.c",
            "symmetric.c",
            "fips202/fips202.c",
        ],
    );
    build.file("src/native/ntruplus.c");
    build.compile(&format!("kpqc_ntruplus_{profile}"));
}

fn build_smaug_t(profile: &str, mode: &str) {
    let root = "vendor/smaug-t/reference_implementation";
    let mut build = base_build(&format!("smaug_t_{profile}"));
    build
        .include(Path::new(root).join("include"))
        .define("SMAUGT_CONFIG_MODE", Some(mode))
        .define(
            "randombytes",
            Some(format!("kpqc_smaug_t_{profile}_randombytes").as_str()),
        );
    rename_wrapper(
        &mut build,
        "smaug_t",
        profile,
        &[
            "randombytes",
            "public_key_bytes",
            "private_key_bytes",
            "ciphertext_bytes",
            "shared_secret_bytes",
            "keypair",
            "encapsulate",
            "decapsulate",
        ],
    );
    add_files(
        &mut build,
        root,
        &[
            "src/cbd.c",
            "src/ciphertext.c",
            "src/dg.c",
            "src/fips202.c",
            "src/hash.c",
            "src/hwt.c",
            "src/indcpa.c",
            "src/kem.c",
            "src/key.c",
            "src/pack.c",
            "src/packring.c",
            "src/poly.c",
            "src/toomcook.c",
            "src/verify.c",
        ],
    );
    build.file("src/native/smaug_t.c");
    build.compile(&format!("kpqc_smaug_t_{profile}"));
}

fn build_provider() {
    let openssl_directory = env::var_os("OPENSSL_DIR")
        .map(PathBuf::from)
        .expect("OPENSSL_DIR must identify an OpenSSL 3.5 or 3.6 installation");
    let include_directory = openssl_directory.join("include");
    let library_directory = env::var_os("OPENSSL_LIBDIR")
        .map(PathBuf::from)
        .or_else(|| {
            let lib64 = openssl_directory.join("lib64");
            lib64.join("libcrypto.so").is_file().then_some(lib64)
        })
        .unwrap_or_else(|| openssl_directory.join("lib"));
    let package_version =
        env::var("CARGO_PKG_VERSION").expect("Cargo must provide CARGO_PKG_VERSION");
    if !include_directory.join("openssl/core_dispatch.h").is_file() {
        panic!("OPENSSL_DIR does not contain OpenSSL provider headers");
    }
    // Cargo features are compiler cfgs. A caller can export a similarly named
    // environment variable even when Cargo has disabled the feature.
    let test_mtls = cfg!(feature = "test-mtls");
    if test_mtls {
        emit_rerun_tree(Path::new("src/test/provider"));
    }
    cc::Build::new()
        .std("c11")
        .warnings(true)
        .warnings_into_errors(true)
        .include("src/native")
        .include(include_directory)
        .define("AUTOBRICKS_KPQC_VERSION", Some(package_version.as_str()))
        .define("KPQC_TEST_MTLS", Some(if test_mtls { "1" } else { "0" }))
        .file("src/native/compat.c")
        .file("src/provider/provider.c")
        .compile("kpqc_provider");
    println!(
        "cargo:rustc-link-search=native={}",
        library_directory.display()
    );
    println!("cargo:rustc-link-lib=dylib=crypto");
    println!("cargo:rerun-if-env-changed=OPENSSL_DIR");
    println!("cargo:rerun-if-env-changed=OPENSSL_LIBDIR");
    println!("cargo:rerun-if-changed=src/provider/provider.c");
    println!("cargo:rerun-if-changed=src/native/native.h");
}

fn main() {
    println!("cargo:rerun-if-changed=VERSION");
    assert_eq!(include_str!("VERSION").trim(), env!("CARGO_PKG_VERSION"));
    emit_rerun_tree(Path::new("src/native"));
    emit_rerun_tree(Path::new("src/provider"));
    emit_rerun_tree(Path::new("vendor"));
    /* Emit the provider archive first so its references pull the following
     * profile archives with a single left-to-right static link pass. */
    build_provider();
    for profile in ["128f", "128s", "192f", "192s", "256f", "256s"] {
        build_aimer(profile);
    }
    for (profile, mode) in [
        ("2", "HAETAE_MODE2"),
        ("3", "HAETAE_MODE3"),
        ("5", "HAETAE_MODE5"),
    ] {
        build_haetae(profile, mode);
    }
    for profile in ["768", "864", "1152"] {
        build_ntruplus(profile);
    }
    for (profile, mode) in [
        ("1", "SMAUGT_MODE1"),
        ("3", "SMAUGT_MODE3"),
        ("5", "SMAUGT_MODE5"),
        ("t", "SMAUGT_MODET"),
    ] {
        build_smaug_t(profile, mode);
    }
}
