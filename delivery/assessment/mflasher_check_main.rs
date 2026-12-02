
// VIBEWARE harness appended to unmodified M-Flasher src/formats.rs.
// Uses the actual upstream parser and AppStatus; no USB and no flash write.
fn main() {
    let args: Vec<String> = std::env::args().collect();
    assert_eq!(args.len(), 3, "package and hexadecimal key required");
    let key = u16::from_str_radix(args[2].trim_start_matches("0x"), 16).unwrap();
    let raw = std::fs::read(&args[1]).unwrap();
    let package = Package::parse(&raw).expect("actual M-Flasher Package::parse");
    assert!(matches!(package.model(), "FM-1" | "MiniFM"), "wrong model");
    assert_eq!(package.flash.len(), 0x93000, "wrong FM-1 package prefix");
    let mut flash = package.flash.clone();
    flash.resize(0x100000, 0xff);
    assert_eq!(app_files_status(&flash, key), AppStatus::Ok);
    assert_ne!(app_files_status(&flash, key ^ 1), AppStatus::Ok, "wrong key accepted");
    let table = app_table(&flash, key);
    let app = table.iter().find(|entry| entry.name == "app.bin").unwrap();
    assert_eq!(app.addr, 0x120);
    assert_eq!(app.len, 0x8dfbc);
    let mut corrupt = flash.clone();
    corrupt[BOOT_AREA + app.addr as usize + 32] ^= 1;
    assert_ne!(app_files_status(&corrupt, key), AppStatus::Ok, "damaged app accepted");
    let mut corrupt_raw = raw.clone();
    corrupt_raw[0] ^= 1;
    assert!(Package::parse(&corrupt_raw).is_err(), "damaged envelope accepted");
    assert!(Package::parse(&raw[..raw.len() / 2]).is_err(), "truncated package accepted");
    println!("PASS: actual M-Flasher parser, FM-1 model, AppStatus OK, wrong key, damaged app, damaged envelope and truncated package");
}
