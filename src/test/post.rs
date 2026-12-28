// TC-061. Link the public Rust API into a separate host image.
use autobricks_kpqc::{KemKeyPair, KemProfile, NativeError};

fn main() {
    let allowed = match std::env::args().nth(1).as_deref() {
        Some("allow") => true,
        Some("deny") => false,
        _ => panic!("expected allow or deny"),
    };
    for _ in 0..2 {
        let mut used = false;
        let result = KemKeyPair::generate(KemProfile::NtruPlus1152, &mut |output| {
            used = true;
            std::fs::File::open("/dev/urandom")
                .and_then(|mut f| std::io::Read::read_exact(&mut f, output))
                .map_err(|_| autobricks_kpqc::EntropyError)
        });
        assert_eq!(used, allowed);
        if allowed {
            assert!(result.is_ok());
        } else {
            assert!(matches!(result, Err(NativeError::Operation)));
        }
    }
}
