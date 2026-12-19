#![no_std]

#[unsafe(export_name = concat!(env!("FORGE_BENCH_ARM"), "_", "quarter32"))]
pub unsafe extern "C" fn quarter32(src: *const f32, dst: *mut f32, len: usize) {
    for i in 0..len {
        unsafe { dst.add(i).write(src.add(i).read() % 0.25f32); }
    }
}

#[unsafe(export_name = concat!(env!("FORGE_BENCH_ARM"), "_", "quarter64"))]
pub unsafe extern "C" fn quarter64(src: *const f64, dst: *mut f64, len: usize) {
    for i in 0..len {
        unsafe { dst.add(i).write(src.add(i).read() % 0.25f64); }
    }
}

#[unsafe(export_name = concat!(env!("FORGE_BENCH_ARM"), "_", "negative15_f32"))]
pub unsafe extern "C" fn negative15_f32(src: *const f32, dst: *mut f32, len: usize) {
    for i in 0..len {
        unsafe { dst.add(i).write(src.add(i).read() % (-0.000030517578125f32)); }
    }
}

#[unsafe(export_name = concat!(env!("FORGE_BENCH_ARM"), "_", "half64"))]
pub unsafe extern "C" fn half64(src: *const f64, dst: *mut f64, len: usize) {
    for i in 0..len {
        unsafe { dst.add(i).write(src.add(i).read() % 0.5f64); }
    }
}

#[unsafe(export_name = concat!(env!("FORGE_BENCH_ARM"), "_", "other32"))]
pub unsafe extern "C" fn other32(src: *const f32, dst: *mut f32, len: usize, divisor: f32) {
    for i in 0..len {
        unsafe { dst.add(i).write(src.add(i).read() % divisor); }
    }
}

#[unsafe(export_name = concat!(env!("FORGE_BENCH_ARM"), "_", "third32"))]
pub unsafe extern "C" fn third32(src: *const f32, dst: *mut f32, len: usize) {
    for i in 0..len {
        unsafe { dst.add(i).write(src.add(i).read() % 3.0f32); }
    }
}
