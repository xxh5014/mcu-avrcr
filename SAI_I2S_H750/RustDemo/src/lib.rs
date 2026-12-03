#![no_std]

use core::panic::PanicInfo;

#[panic_handler]
fn panic(_info: &PanicInfo) -> ! {
    loop {}
}

unsafe extern "C" {
    fn rust_uart_write2(data: *const u8, length: u16) -> i32;
}

#[no_mangle]
pub extern "C" fn rust_demo_run() -> i32 {
    let values = [1_u32, 2, 3];
    let sum = values.iter().copied().sum::<u32>();
    let message: &[u8] = if sum == 6 {
        b"Rust demo PASS: 1 + 2 + 3 = 6\r\n"
    } else {
        b"Rust demo FAIL: arithmetic check\r\n"
    };

    let status = unsafe { rust_uart_write2(message.as_ptr(), message.len() as u16) };
    if status != 0 {
        return status;
    }

    if sum == 6 { 0 } else { -1 }
}
