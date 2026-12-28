#![deny(unsafe_op_in_unsafe_fn)]

mod native;

use std::ffi::{c_int, c_void};

pub use native::{
    EntropyError, KemKeyPair, KemProfile, NativeError, SignatureKeyPair, SignatureProfile,
};

unsafe extern "C" {
    fn kpqc_provider_init(
        handle: *const c_void,
        input: *const c_void,
        output: *mut *const c_void,
        provider: *mut *mut c_void,
    ) -> c_int;
}

/// Initialize the provider and publish its dispatch only after startup checks.
///
/// # Safety
/// OpenSSL must supply its live core handle, a terminated dispatch table and
/// separate writable output slots as specified by the OpenSSL 3 provider ABI.
#[unsafe(no_mangle)]
pub unsafe extern "C" fn OSSL_provider_init(
    handle: *const c_void,
    input: *const c_void,
    output: *mut *const c_void,
    provider: *mut *mut c_void,
) -> c_int {
    // SAFETY: OpenSSL calls this exported entry point with the provider ABI
    // values defined by the headers used to compile the C dispatch shim.
    unsafe { kpqc_provider_init(handle, input, output, provider) }
}
