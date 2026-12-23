// SPDX-License-Identifier: GPL-3.0-only

//! Page-aligned keyring transport for pointer and NoMount multipage requests.

#[cfg(any(target_os = "linux", target_os = "android"))]
pub use platform::{PageBuffer, add_key};

#[cfg(not(any(target_os = "linux", target_os = "android")))]
pub use stub::{PageBuffer, add_key};

/// Keyring channel of the selected VFS kernel provider.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum KeyringChannel {
    /// Hybrid Mount's own implementation.
    Hybridmount,
    /// Upstream NoMount.
    Nomount,
}

#[cfg(any(target_os = "linux", target_os = "android"))]
impl KeyringChannel {
    const fn as_cstr(self) -> &'static std::ffi::CStr {
        match self {
            Self::Hybridmount => c"hybridmount",
            Self::Nomount => c"nomount",
        }
    }
}

pub const LINUX_ECANCELED: i32 = 125;

/// The legacy descriptor is a native pointer. The extended descriptor is
/// packed u64 address, u32 byte length, u32 reserved even for 32-bit clients.
#[cfg(any(target_os = "linux", target_os = "android", test))]
fn key_descriptor(addr: usize, len: usize) -> ([u8; 16], usize) {
    let mut bytes = [0; 16];
    if len == crate::mount::vfs::protocol::PAYLOAD_LEN {
        bytes[..size_of::<usize>()].copy_from_slice(&addr.to_ne_bytes());
        return (bytes, size_of::<usize>());
    }
    bytes[..8].copy_from_slice(&(addr as u64).to_ne_bytes());
    bytes[8..12].copy_from_slice(&(len as u32).to_ne_bytes());
    (bytes, bytes.len())
}

/// The key type's preparse hook returns `-ECANCELED` once it has handled the payload, so
/// that no key is created; `-ECANCELED` here means the payload was delivered. The real
/// result is in the payload's status field, checked by the caller.
fn interpret_add_key(ret: i64, errno: i32) -> std::io::Result<()> {
    if ret < 0 && errno != LINUX_ECANCELED {
        return Err(std::io::Error::from_raw_os_error(errno));
    }
    Ok(())
}

#[cfg(any(target_os = "linux", target_os = "android"))]
mod platform {
    use std::io;
    use std::ptr::NonNull;

    use super::KeyringChannel;

    pub struct PageBuffer {
        ptr: NonNull<u8>,
        len: usize,
    }

    impl PageBuffer {
        pub fn new(len: usize) -> io::Result<Self> {
            // SAFETY: the mapping stays valid until Drop; the length is fixed.
            let addr = unsafe {
                libc::mmap(
                    std::ptr::null_mut(),
                    len,
                    libc::PROT_READ | libc::PROT_WRITE,
                    libc::MAP_PRIVATE | libc::MAP_ANONYMOUS,
                    -1,
                    0,
                )
            };
            if addr == libc::MAP_FAILED {
                return Err(io::Error::last_os_error());
            }
            let ptr = NonNull::new(addr.cast::<u8>())
                .ok_or_else(|| io::Error::other("mmap returned null"))?;
            Ok(Self { ptr, len })
        }

        pub fn as_mut_slice(&mut self) -> &mut [u8] {
            // SAFETY: pointer from mmap, fixed length, exclusive via &mut self.
            unsafe { std::slice::from_raw_parts_mut(self.ptr.as_ptr(), self.len) }
        }
    }

    impl Drop for PageBuffer {
        fn drop(&mut self) {
            // SAFETY: pointer and length come from the same mmap.
            unsafe {
                libc::munmap(self.ptr.as_ptr().cast(), self.len);
            }
        }
    }

    #[cfg(target_arch = "aarch64")]
    const SYS_ADD_KEY: libc::c_long = 217;
    #[cfg(target_arch = "arm")]
    const SYS_ADD_KEY: libc::c_long = 309;
    #[cfg(target_arch = "x86_64")]
    const SYS_ADD_KEY: libc::c_long = 248;
    #[cfg(target_arch = "riscv64")]
    const SYS_ADD_KEY: libc::c_long = 217;

    pub fn add_key(page: &mut [u8], channel: KeyringChannel) -> io::Result<()> {
        let (descriptor, len) = super::key_descriptor(page.as_mut_ptr() as usize, page.len());
        // SAFETY: descriptor contains the address of this exclusively borrowed mapping.
        // Both buffers live until the synchronous add_key call returns.
        let ret = unsafe {
            libc::syscall(
                SYS_ADD_KEY,
                channel.as_cstr().as_ptr(),
                c"trigger".as_ptr(),
                descriptor.as_ptr(),
                len,
                -1_i32,
            )
        };
        if ret < 0 {
            // -ECANCELED means the payload was handled; no key is created by design.
            let errno = io::Error::last_os_error().raw_os_error().unwrap_or(0);
            return super::interpret_add_key(ret as i64, errno);
        }
        Ok(())
    }
}

#[cfg(not(any(target_os = "linux", target_os = "android")))]
mod stub {
    use std::io;

    use super::KeyringChannel;

    pub struct PageBuffer {
        bytes: Vec<u8>,
    }

    impl PageBuffer {
        pub fn new(len: usize) -> io::Result<Self> {
            Ok(Self {
                bytes: vec![0_u8; len],
            })
        }

        pub fn as_mut_slice(&mut self) -> &mut [u8] {
            &mut self.bytes
        }
    }

    pub fn add_key(_page: &mut [u8], _channel: KeyringChannel) -> io::Result<()> {
        Err(io::Error::new(
            io::ErrorKind::Unsupported,
            "vfs keyring is linux/android only",
        ))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn key_descriptor_uses_the_request_length_even_in_a_larger_mapping() {
        let (short, len) = key_descriptor(0x1234, 4096);
        assert_eq!(&short[..len], &0x1234_usize.to_ne_bytes());
        let (extended, len) = key_descriptor(0x1234, 65536);
        assert_eq!(len, 16);
        assert_eq!(&extended[..8], &0x1234_u64.to_ne_bytes());
        assert_eq!(&extended[8..12], &65536_u32.to_ne_bytes());
        assert_eq!(&extended[12..], &[0; 4]);
    }

    #[test]
    fn page_buffer_exposes_one_payload() {
        let mut page = PageBuffer::new(crate::mount::vfs::protocol::PAYLOAD_LEN).unwrap();
        assert_eq!(
            page.as_mut_slice().len(),
            crate::mount::vfs::protocol::PAYLOAD_LEN
        );
    }

    #[test]
    fn interpret_add_key_treats_ecanceled_as_success() {
        assert!(interpret_add_key(-1, LINUX_ECANCELED).is_ok());
    }

    #[test]
    fn interpret_add_key_rejects_other_errno() {
        assert!(interpret_add_key(-1, 13).is_err());
    }

    #[test]
    fn interpret_add_key_accepts_non_negative_ret() {
        assert!(interpret_add_key(42, 0).is_ok());
    }
}
