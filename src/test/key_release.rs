// TC-054. Only the unit-test executable replaces the allocator.
use super::*;
use std::alloc::{GlobalAlloc, Layout, System};
use std::cell::Cell;

#[derive(Clone, Copy, Debug, PartialEq)]
enum Observation {
    Idle,
    Armed(usize, usize),
    Cleared,
    Residue,
}

thread_local! {
    // No heap allocation, formatting or panics inside the allocator.
    static WATCH: Cell<Observation> = const { Cell::new(Observation::Idle) };
}

struct Probe;

#[global_allocator]
static ALLOCATOR: Probe = Probe;

// SAFETY: All allocations and releases use System with the original layout.
unsafe impl GlobalAlloc for Probe {
    unsafe fn alloc(&self, layout: Layout) -> *mut u8 {
        // SAFETY: The caller supplied a valid allocation layout.
        unsafe { System.alloc(layout) }
    }

    unsafe fn dealloc(&self, ptr: *mut u8, layout: Layout) {
        let _ = WATCH.try_with(|watch| {
            if let Observation::Armed(address, len) = watch.get() {
                if ptr as usize == address && layout.size() == len {
                    let mut residue = 0;
                    for i in 0..len {
                        // SAFETY: This is the watched, fully initialized Vec<u8>.
                        // Its allocation remains live until System.dealloc below.
                        residue |= unsafe { ptr.add(i).read_volatile() };
                    }
                    watch.set(if residue == 0 {
                        Observation::Cleared
                    } else {
                        Observation::Residue
                    });
                }
            }
        });
        // SAFETY: The pointer and layout are unchanged and still owned here.
        unsafe { System.dealloc(ptr, layout) }
    }
}

fn watch(bytes: &[u8]) {
    assert!(bytes.iter().any(|&byte| byte != 0));
    WATCH.set(Observation::Armed(bytes.as_ptr() as usize, bytes.len()));
}

#[test]
fn private_keys_are_erased_before_deallocation() {
    // Negative control with synthetic bytes only, never key material.
    let control = vec![0xa5; 32];
    watch(&control);
    drop(control);
    assert_eq!(WATCH.replace(Observation::Idle), Observation::Residue);

    let mut entropy = super::tests::entropy();
    for profile in [SignatureProfile::Aimer256s, SignatureProfile::Haetae5] {
        let pair = SignatureKeyPair::generate(profile, &mut entropy).unwrap();
        watch(&pair.private_key);
        drop(pair);
        assert_eq!(WATCH.replace(Observation::Idle), Observation::Cleared);
        println!("[TC-054][PASS] Rust {profile:?}");
    }
    for profile in [KemProfile::NtruPlus1152, KemProfile::SmaugT5] {
        let pair = KemKeyPair::generate(profile, &mut entropy).unwrap();
        watch(&pair.private_key);
        drop(pair);
        assert_eq!(WATCH.replace(Observation::Idle), Observation::Cleared);
        println!("[TC-054][PASS] Rust {profile:?}");
    }
}
