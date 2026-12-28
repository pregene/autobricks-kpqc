use std::ffi::c_void;
use std::panic::{AssertUnwindSafe, catch_unwind};
use std::ptr;

type EntropyCallback = unsafe extern "C" fn(*mut c_void, *mut u8, usize) -> i32;

unsafe extern "C" {
    fn kpqc_ready() -> std::ffi::c_int;
    fn kpqc_aimer_public_key_bytes() -> usize;
    fn kpqc_aimer_private_key_bytes() -> usize;
    fn kpqc_aimer_signature_bytes() -> usize;
    fn kpqc_aimer_keypair(
        public_key: *mut u8,
        private_key: *mut u8,
        callback: EntropyCallback,
        context: *mut c_void,
    ) -> i32;
    fn kpqc_aimer_sign(
        signature: *mut u8,
        signature_length: *mut usize,
        message: *const u8,
        message_length: usize,
        private_key: *const u8,
        callback: EntropyCallback,
        context: *mut c_void,
    ) -> i32;
    fn kpqc_aimer_verify(
        signature: *const u8,
        signature_length: usize,
        message: *const u8,
        message_length: usize,
        public_key: *const u8,
    ) -> i32;

    fn kpqc_haetae_public_key_bytes() -> usize;
    fn kpqc_haetae_private_key_bytes() -> usize;
    fn kpqc_haetae_signature_bytes() -> usize;
    fn kpqc_haetae_keypair(
        public_key: *mut u8,
        private_key: *mut u8,
        callback: EntropyCallback,
        context: *mut c_void,
    ) -> i32;
    fn kpqc_haetae_sign(
        signature: *mut u8,
        signature_length: *mut usize,
        message: *const u8,
        message_length: usize,
        private_key: *const u8,
        callback: EntropyCallback,
        context: *mut c_void,
    ) -> i32;
    fn kpqc_haetae_verify(
        signature: *const u8,
        signature_length: usize,
        message: *const u8,
        message_length: usize,
        public_key: *const u8,
    ) -> i32;

    fn kpqc_ntruplus_public_key_bytes() -> usize;
    fn kpqc_ntruplus_private_key_bytes() -> usize;
    fn kpqc_ntruplus_ciphertext_bytes() -> usize;
    fn kpqc_ntruplus_shared_secret_bytes() -> usize;
    fn kpqc_ntruplus_keypair(
        public_key: *mut u8,
        private_key: *mut u8,
        callback: EntropyCallback,
        context: *mut c_void,
    ) -> i32;
    fn kpqc_ntruplus_encapsulate(
        ciphertext: *mut u8,
        shared_secret: *mut u8,
        public_key: *const u8,
        callback: EntropyCallback,
        context: *mut c_void,
    ) -> i32;
    fn kpqc_ntruplus_decapsulate(
        shared_secret: *mut u8,
        ciphertext: *const u8,
        private_key: *const u8,
    ) -> i32;

    fn kpqc_smaug_t_public_key_bytes() -> usize;
    fn kpqc_smaug_t_private_key_bytes() -> usize;
    fn kpqc_smaug_t_ciphertext_bytes() -> usize;
    fn kpqc_smaug_t_shared_secret_bytes() -> usize;
    fn kpqc_smaug_t_keypair(
        public_key: *mut u8,
        private_key: *mut u8,
        callback: EntropyCallback,
        context: *mut c_void,
    ) -> i32;
    fn kpqc_smaug_t_encapsulate(
        ciphertext: *mut u8,
        shared_secret: *mut u8,
        public_key: *const u8,
        callback: EntropyCallback,
        context: *mut c_void,
    ) -> i32;
    fn kpqc_smaug_t_decapsulate(
        shared_secret: *mut u8,
        ciphertext: *const u8,
        private_key: *const u8,
    ) -> i32;
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum SignatureProfile {
    Aimer256s,
    Haetae5,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum KemProfile {
    NtruPlus1152,
    SmaugT5,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum NativeError {
    Entropy,
    InvalidInput,
    Operation,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct EntropyError;

pub struct SignatureKeyPair {
    profile: SignatureProfile,
    public_key: Vec<u8>,
    private_key: Vec<u8>,
}

pub struct KemKeyPair {
    profile: KemProfile,
    public_key: Vec<u8>,
    private_key: Vec<u8>,
}

fn clear(bytes: &mut [u8]) {
    for byte in bytes {
        // SAFETY: `byte` is a valid unique pointer for the duration of this
        // write. Volatile writes prevent this explicit cleanup from being
        // removed as a dead store.
        unsafe { ptr::write_volatile(byte, 0) };
    }
}

unsafe extern "C" fn entropy_trampoline<F>(
    context: *mut c_void,
    output: *mut u8,
    output_length: usize,
) -> i32
where
    F: FnMut(&mut [u8]) -> Result<(), EntropyError>,
{
    if context.is_null() || (output.is_null() && output_length != 0) {
        return 0;
    }
    // SAFETY: The caller passes the same live callback pointer supplied to
    // the native wrapper for the synchronous duration of one operation.
    let callback = unsafe { &mut *(context.cast::<F>()) };
    // SAFETY: The native adapter supplies a writable output buffer of exactly
    // `output_length` bytes. A null pointer is accepted only for length zero.
    let output_pointer = if output_length == 0 {
        ptr::NonNull::<u8>::dangling().as_ptr()
    } else {
        output
    };
    let output = unsafe { std::slice::from_raw_parts_mut(output_pointer, output_length) };
    match catch_unwind(AssertUnwindSafe(|| callback(output))) {
        Ok(Ok(())) => 1,
        Ok(Err(_)) | Err(_) => 0,
    }
}

fn with_entropy<F, T>(
    entropy: &mut F,
    operation: impl FnOnce(EntropyCallback, *mut c_void) -> T,
) -> T
where
    F: FnMut(&mut [u8]) -> Result<(), EntropyError>,
{
    operation(
        entropy_trampoline::<F>,
        (entropy as *mut F).cast::<c_void>(),
    )
}

fn require_post() -> Result<(), NativeError> {
    // SAFETY: no arguments, synchronized internally for the lifetime of this image.
    if unsafe { kpqc_ready() } == 1 {
        Ok(())
    } else {
        Err(NativeError::Operation)
    }
}

impl SignatureProfile {
    fn sizes(self) -> (usize, usize, usize) {
        // SAFETY: Size accessors take no pointers and return compile-time
        // constants from the pinned native implementation.
        unsafe {
            match self {
                Self::Aimer256s => (
                    kpqc_aimer_public_key_bytes(),
                    kpqc_aimer_private_key_bytes(),
                    kpqc_aimer_signature_bytes(),
                ),
                Self::Haetae5 => (
                    kpqc_haetae_public_key_bytes(),
                    kpqc_haetae_private_key_bytes(),
                    kpqc_haetae_signature_bytes(),
                ),
            }
        }
    }
}

impl SignatureKeyPair {
    pub fn generate<F>(profile: SignatureProfile, entropy: &mut F) -> Result<Self, NativeError>
    where
        F: FnMut(&mut [u8]) -> Result<(), EntropyError>,
    {
        require_post()?;
        let (public_length, private_length, _) = profile.sizes();
        let mut public_key = vec![0_u8; public_length];
        let mut private_key = vec![0_u8; private_length];
        let result = with_entropy(entropy, |callback, context| {
            // SAFETY: Both output buffers have the exact sizes reported by
            // the same pinned implementation.
            unsafe {
                match profile {
                    SignatureProfile::Aimer256s => kpqc_aimer_keypair(
                        public_key.as_mut_ptr(),
                        private_key.as_mut_ptr(),
                        callback,
                        context,
                    ),
                    SignatureProfile::Haetae5 => kpqc_haetae_keypair(
                        public_key.as_mut_ptr(),
                        private_key.as_mut_ptr(),
                        callback,
                        context,
                    ),
                }
            }
        });
        if result != 0 {
            clear(&mut public_key);
            clear(&mut private_key);
            return Err(NativeError::Operation);
        }
        Ok(Self {
            profile,
            public_key,
            private_key,
        })
    }

    pub fn public_key(&self) -> &[u8] {
        &self.public_key
    }

    pub fn sign<F>(&self, message: &[u8], entropy: &mut F) -> Result<Vec<u8>, NativeError>
    where
        F: FnMut(&mut [u8]) -> Result<(), EntropyError>,
    {
        require_post()?;
        let (_, _, maximum_signature_length) = self.profile.sizes();
        let mut signature = vec![0_u8; maximum_signature_length];
        let mut signature_length = maximum_signature_length;
        let result = with_entropy(entropy, |callback, context| {
            // SAFETY: Native inputs point to live slices and the signature
            // buffer is the reported maximum size.
            unsafe {
                match self.profile {
                    SignatureProfile::Aimer256s => kpqc_aimer_sign(
                        signature.as_mut_ptr(),
                        &mut signature_length,
                        message.as_ptr(),
                        message.len(),
                        self.private_key.as_ptr(),
                        callback,
                        context,
                    ),
                    SignatureProfile::Haetae5 => kpqc_haetae_sign(
                        signature.as_mut_ptr(),
                        &mut signature_length,
                        message.as_ptr(),
                        message.len(),
                        self.private_key.as_ptr(),
                        callback,
                        context,
                    ),
                }
            }
        });
        if result != 0 || signature_length > maximum_signature_length {
            clear(&mut signature);
            return Err(NativeError::Operation);
        }
        signature.truncate(signature_length);
        Ok(signature)
    }

    pub fn verify(&self, message: &[u8], signature: &[u8]) -> bool {
        if require_post().is_err() {
            return false;
        }
        // SAFETY: All pointers refer to live slices, and verification does
        // not retain them after the call.
        unsafe {
            match self.profile {
                SignatureProfile::Aimer256s => {
                    kpqc_aimer_verify(
                        signature.as_ptr(),
                        signature.len(),
                        message.as_ptr(),
                        message.len(),
                        self.public_key.as_ptr(),
                    ) == 0
                }
                SignatureProfile::Haetae5 => {
                    kpqc_haetae_verify(
                        signature.as_ptr(),
                        signature.len(),
                        message.as_ptr(),
                        message.len(),
                        self.public_key.as_ptr(),
                    ) == 0
                }
            }
        }
    }
}

impl Drop for SignatureKeyPair {
    fn drop(&mut self) {
        clear(&mut self.private_key);
    }
}

impl KemProfile {
    fn sizes(self) -> (usize, usize, usize, usize) {
        // SAFETY: Size accessors return compile-time constants.
        unsafe {
            match self {
                Self::NtruPlus1152 => (
                    kpqc_ntruplus_public_key_bytes(),
                    kpqc_ntruplus_private_key_bytes(),
                    kpqc_ntruplus_ciphertext_bytes(),
                    kpqc_ntruplus_shared_secret_bytes(),
                ),
                Self::SmaugT5 => (
                    kpqc_smaug_t_public_key_bytes(),
                    kpqc_smaug_t_private_key_bytes(),
                    kpqc_smaug_t_ciphertext_bytes(),
                    kpqc_smaug_t_shared_secret_bytes(),
                ),
            }
        }
    }
}

impl KemKeyPair {
    pub fn generate<F>(profile: KemProfile, entropy: &mut F) -> Result<Self, NativeError>
    where
        F: FnMut(&mut [u8]) -> Result<(), EntropyError>,
    {
        require_post()?;
        let (public_length, private_length, _, _) = profile.sizes();
        let mut public_key = vec![0_u8; public_length];
        let mut private_key = vec![0_u8; private_length];
        let result = with_entropy(entropy, |callback, context| {
            // SAFETY: Output buffers use the pinned implementation sizes.
            unsafe {
                match profile {
                    KemProfile::NtruPlus1152 => kpqc_ntruplus_keypair(
                        public_key.as_mut_ptr(),
                        private_key.as_mut_ptr(),
                        callback,
                        context,
                    ),
                    KemProfile::SmaugT5 => kpqc_smaug_t_keypair(
                        public_key.as_mut_ptr(),
                        private_key.as_mut_ptr(),
                        callback,
                        context,
                    ),
                }
            }
        });
        if result != 0 {
            clear(&mut public_key);
            clear(&mut private_key);
            return Err(NativeError::Operation);
        }
        Ok(Self {
            profile,
            public_key,
            private_key,
        })
    }

    pub fn public_key(&self) -> &[u8] {
        &self.public_key
    }

    pub fn encapsulate<F>(&self, entropy: &mut F) -> Result<(Vec<u8>, Vec<u8>), NativeError>
    where
        F: FnMut(&mut [u8]) -> Result<(), EntropyError>,
    {
        require_post()?;
        let (_, _, ciphertext_length, secret_length) = self.profile.sizes();
        let mut ciphertext = vec![0_u8; ciphertext_length];
        let mut shared_secret = vec![0_u8; secret_length];
        let result = with_entropy(entropy, |callback, context| {
            // SAFETY: All buffers use the exact pinned implementation sizes.
            unsafe {
                match self.profile {
                    KemProfile::NtruPlus1152 => kpqc_ntruplus_encapsulate(
                        ciphertext.as_mut_ptr(),
                        shared_secret.as_mut_ptr(),
                        self.public_key.as_ptr(),
                        callback,
                        context,
                    ),
                    KemProfile::SmaugT5 => kpqc_smaug_t_encapsulate(
                        ciphertext.as_mut_ptr(),
                        shared_secret.as_mut_ptr(),
                        self.public_key.as_ptr(),
                        callback,
                        context,
                    ),
                }
            }
        });
        if result != 0 {
            clear(&mut ciphertext);
            clear(&mut shared_secret);
            return Err(NativeError::Operation);
        }
        Ok((ciphertext, shared_secret))
    }

    pub fn decapsulate(&self, ciphertext: &[u8]) -> Result<Vec<u8>, NativeError> {
        require_post()?;
        let (_, _, required_ciphertext_length, secret_length) = self.profile.sizes();
        if ciphertext.len() != required_ciphertext_length {
            return Err(NativeError::InvalidInput);
        }
        let mut shared_secret = vec![0_u8; secret_length];
        // SAFETY: Ciphertext length was checked and private/output buffers use
        // the exact pinned implementation sizes.
        let result = unsafe {
            match self.profile {
                KemProfile::NtruPlus1152 => kpqc_ntruplus_decapsulate(
                    shared_secret.as_mut_ptr(),
                    ciphertext.as_ptr(),
                    self.private_key.as_ptr(),
                ),
                KemProfile::SmaugT5 => kpqc_smaug_t_decapsulate(
                    shared_secret.as_mut_ptr(),
                    ciphertext.as_ptr(),
                    self.private_key.as_ptr(),
                ),
            }
        };
        if result != 0 {
            clear(&mut shared_secret);
            return Err(NativeError::Operation);
        }
        Ok(shared_secret)
    }
}

impl Drop for KemKeyPair {
    fn drop(&mut self) {
        clear(&mut self.private_key);
    }
}

#[cfg(test)]
#[path = "test/key_release.rs"]
mod key_release;

#[cfg(test)]
mod tests {
    use super::*;

    pub(super) fn entropy() -> impl FnMut(&mut [u8]) -> Result<(), EntropyError> {
        let mut state = 0x6a09_e667_f3bc_c909_u64;
        move |output| {
            for byte in output {
                state ^= state << 13;
                state ^= state >> 7;
                state ^= state << 17;
                *byte = state as u8;
            }
            Ok(())
        }
    }

    #[test]
    fn signature_profiles_sign_verify_and_reject_tampering() {
        println!("[UNIT][START] signature adapters: sign, verify, tamper rejection");
        for profile in [SignatureProfile::Aimer256s, SignatureProfile::Haetae5] {
            println!("[UNIT][CASE] signature profile={profile:?}");
            let mut random = entropy();
            let key = SignatureKeyPair::generate(profile, &mut random).unwrap();
            let message = b"Autobricks KpqC\0message";
            let signature = key.sign(message, &mut random).unwrap();
            assert!(key.verify(message, &signature));
            assert!(!key.verify(b"Autobricks KpqC\0tampered", &signature));
            println!("[UNIT][PASS] signature profile={profile:?}");
        }
        println!("[UNIT][PASS] signature adapters");
    }

    #[test]
    fn kem_profiles_agree_and_reject_bad_lengths() {
        println!("[UNIT][START] KEM adapters: agreement and invalid length");
        for profile in [KemProfile::NtruPlus1152, KemProfile::SmaugT5] {
            println!("[UNIT][CASE] KEM profile={profile:?}");
            let mut random = entropy();
            let key = KemKeyPair::generate(profile, &mut random).unwrap();
            let (ciphertext, sender_secret) = key.encapsulate(&mut random).unwrap();
            let recipient_secret = key.decapsulate(&ciphertext).unwrap();
            assert_eq!(sender_secret, recipient_secret);
            assert_eq!(
                key.decapsulate(&ciphertext[..ciphertext.len() - 1]),
                Err(NativeError::InvalidInput)
            );
            println!("[UNIT][PASS] KEM profile={profile:?}");
        }
        println!("[UNIT][PASS] KEM adapters");
    }

    #[test]
    fn entropy_failure_is_propagated() {
        println!("[UNIT][START] entropy failure propagation");
        let mut failing = |_output: &mut [u8]| Err(EntropyError);
        assert!(SignatureKeyPair::generate(SignatureProfile::Haetae5, &mut failing).is_err());
        assert!(KemKeyPair::generate(KemProfile::SmaugT5, &mut failing).is_err());
        println!("[UNIT][PASS] entropy failure propagation");
    }
}
