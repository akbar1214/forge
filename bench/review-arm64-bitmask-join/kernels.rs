#![no_std]
#![feature(core_intrinsics,repr_simd)]
#![allow(internal_features)]
use core::intrinsics::simd::{simd_bitmask,simd_gt};
#[repr(simd)]
#[derive(Copy,Clone)]
struct Byte([u8;16]);
#[repr(simd)]
struct Cmp([i8;16]);
#[cfg_attr(backend_llvm, unsafe(export_name = "llvm_threshold32"))]
#[cfg_attr(backend_main, unsafe(export_name = "main_threshold32"))]
#[cfg_attr(backend_patch, unsafe(export_name = "patch_threshold32"))]
#[cfg_attr(not(any(backend_llvm, backend_main, backend_patch)), unsafe(no_mangle))]
pub unsafe extern "C" fn threshold32(a:*const u8,o:*mut u32,n:usize, t:u8) {
    unsafe {
        for i in 0..n {
            let ptr=a.add(i*32);
            let v0=ptr.cast::<Byte>().read_unaligned();
            let v1=ptr.add(16).cast::<Byte>().read_unaligned();
            let mask0:Cmp=simd_gt(v0,Byte([t;16]));
            let mask1:Cmp=simd_gt(v1,Byte([t;16]));
            let l:u16=simd_bitmask(mask0);
            let h:u16=simd_bitmask(mask1);
            o.add(i).write_unaligned(u32::from(l) | (u32::from(h) << 16));
        }
    }
}
#[repr(simd)]
#[derive(Copy,Clone)]
struct Byte32([u8;32]);
#[repr(simd)]
struct Cmp32([i8;32]);
#[cfg_attr(backend_llvm, unsafe(export_name = "llvm_wide_threshold32"))]
#[cfg_attr(backend_main, unsafe(export_name = "main_wide_threshold32"))]
#[cfg_attr(backend_patch, unsafe(export_name = "patch_wide_threshold32"))]
#[cfg_attr(not(any(backend_llvm, backend_main, backend_patch)), unsafe(no_mangle))]
pub unsafe extern "C" fn wide_threshold32(a:*const u8,o:*mut u32,n:usize,t:u8) {
    unsafe { for i in 0..n {
        let v = a.add(i * 32).cast::<Byte32>().read_unaligned();
        let c: Cmp32 = simd_gt(v, Byte32([t;32]));
        o.add(i).write_unaligned(simd_bitmask(c));
    }}
}
