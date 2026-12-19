#![no_std]

#[inline(never)]
#[cfg_attr(forge_main, unsafe(export_name = "main_energy"))]
#[cfg_attr(forge_fix, unsafe(export_name = "forge_energy"))]
#[cfg_attr(llvm_ref, unsafe(export_name = "llvm_energy"))]
pub unsafe extern "C" fn energy(p: *const i16, n: usize, seed: u64) -> u64 {
    let s = unsafe { core::slice::from_raw_parts(p, n) };
    s.iter().fold(seed, |acc, &x| {
        let v = i32::from(x);
        acc.wrapping_add((v * v) as u64)
    })
}
