#![feature(portable_simd)]
use core::simd::{u8x16,u16x8,u32x4};
macro_rules! kernels { ($name:ident, $t:ty) => {
#[unsafe(no_mangle)]
pub unsafe extern "C" fn $name(a: *const $t, b: *const $t, out: *mut $t, n: usize) {
    for i in 0..n {
        let (a,b) = unsafe { (a.add(i).read_unaligned(), b.add(i).read_unaligned()) };
        let x = (a & b) + ((a ^ b) >> 1) + ((a ^ b) & <$t>::splat(1));
        unsafe { out.add(i).write_unaligned(x); }
    }
}
} }
#[cfg(base)]
kernels!(base_avg_u8,u8x16);
#[cfg(base)]
kernels!(base_avg_u16,u16x8);
#[cfg(base)]
kernels!(base_avg_u32,u32x4);
#[cfg(patched)]
kernels!(patched_avg_u8,u8x16);
#[cfg(patched)]
kernels!(patched_avg_u16,u16x8);
#[cfg(patched)]
kernels!(patched_avg_u32,u32x4);
#[cfg(not(any(base, patched)))]
kernels!(llvm_avg_u8,u8x16);
#[cfg(not(any(base, patched)))]
kernels!(llvm_avg_u16,u16x8);
#[cfg(not(any(base, patched)))]
kernels!(llvm_avg_u32,u32x4);
