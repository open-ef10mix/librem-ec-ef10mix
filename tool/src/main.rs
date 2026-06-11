// SPDX-License-Identifier: MIT

use clap::{Arg, App, AppSettings, SubCommand};
use ectool::{
    Access,
    AccessHid,
    AccessLpcLinux,
    AccessLpcSim,
    Ec,
    Error,
    Firmware,
    StdTimeout,
    Spi,
    SpiRom,
    SpiTarget,
};
use hidapi::HidApi;
use std::{
    fmt::Display,
    fs,
    process,
    str::{self, FromStr},
    time::Duration,
    thread,
};

fn probe(ec: &mut Ec<Box<dyn Access>>) -> Result<(), Error> {
    // Ec always probes at startup to check the protocol version.  Just show
    // the results.

    println!("probe:");
    println!(" protocol version: {:02X?}", ec.protocol_version());
    println!(" feature flags:    {:02X?}", ec.feature_flags());

    Ok(())
}

unsafe fn console(ec: &mut Ec<Box<dyn Access>>) -> Result<(), Error> {
    //TODO: driver support for reading debug region?
    let access = ec.access();

    let mut head = access.read_debug(0)? as usize;
    loop {
        let tail = access.read_debug(0)? as usize;
        if tail == 0 || head == tail {
            thread::sleep(Duration::from_millis(1));
        } else {
            while head != tail {
                head += 1;
                if head >= 256 { head = 1; }
                let c = access.read_debug(head as u8)?;
                print!("{}", c as char);
            }
        }
    }
}

unsafe fn flash_read<S: Spi>(spi: &mut SpiRom<S, StdTimeout>, rom: &mut [u8], sector_size: usize) -> Result<(), Error> {
    let mut address = 0;
    while address < rom.len() {
        eprint!("\rSPI Read {}K", address / 1024);
        let next_address = address + sector_size;
        let count = spi.read_at(address as u32, &mut rom[address..next_address])?;
        if count != sector_size {
            eprintln!("\ncount {} did not match sector size {}", count, sector_size);
            return Err(Error::Verify);
        }
        address = next_address;
    }
    eprintln!("\rSPI Read {}K", address / 1024);
    Ok(())
}

unsafe fn flash_inner(ec: &mut Ec<Box<dyn Access>>, firmware: &Firmware, target: SpiTarget, scratch: bool) -> Result<(), Error> {
    let rom_size = 128 * 1024;

    let mut new_rom = firmware.data.to_vec();
    while new_rom.len() < rom_size {
        new_rom.push(0xFF);
    }

    let mut spi_bus = ec.spi(target, scratch)?;
    let mut spi = SpiRom::new(
        &mut spi_bus,
        StdTimeout::new(Duration::new(1, 0))
    );
    let sector_size = spi.sector_size();

    let mut rom = vec![0xFF; rom_size];
    flash_read(&mut spi, &mut rom, sector_size)?;

    eprintln!("Saving ROM to backup.rom");
    fs::write("backup.rom", &rom).map_err(|_| Error::Verify)?;

    // Program chip, sector by sector
    //TODO: write signature last
    {
        let mut address = 0;
        while address < rom_size {
            eprint!("\rSPI Write {}K", address / 1024);

            let next_address = address + sector_size;

            let mut matches = true;
            let mut erased = true;
            let mut new_erased = true;
            for i in address..next_address {
                if rom[i] != new_rom[i] {
                    matches = false;
                }
                if rom[i] != 0xFF {
                    erased = false;
                }
                if new_rom[i] != 0xFF {
                    new_erased = false;
                }
            }

            if ! matches {
                if ! erased {
                    spi.erase_sector(address as u32)?;
                }
                if ! new_erased {
                    let count = spi.write_at(address as u32, &new_rom[address..next_address])?;
                    if count != sector_size {
                        eprintln!("\nWrite count {} did not match sector size {}", count, sector_size);
                        return Err(Error::Verify);
                    }
                }
            }

            address = next_address;
        }
        eprintln!("\rSPI Write {}K", address / 1024);

        // Verify chip write
        flash_read(&mut spi, &mut rom, sector_size)?;
        for i in 0..rom.len() {
            if rom[i] != new_rom[i] {
                eprintln!("Failed to program: {:X} is {:X} instead of {:X}", i, rom[i], new_rom[i]);
                return Err(Error::Verify);
            }
        }
    }

    eprintln!("Successfully programmed SPI ROM");

    Ok(())
}

/// Prepare to flash a firmware image.  Display the file board/version, EC
/// board/version, make sure the boards match, and sync disks before flashing.
unsafe fn flash_prepare(ec: &mut Ec<Box<dyn Access>>, firmware: &Firmware) -> Result<(), Error> {
    println!("file board: {:?}", str::from_utf8(firmware.board));
    println!("file version: {:?}", str::from_utf8(firmware.version));

    let data_size = ec.access().data_size();

    {
        let mut data = vec![0; data_size];
        let size = ec.board(&mut data)?;

        let ec_board = &data[..size];
        println!("ec board: {:?}", str::from_utf8(ec_board));

        if ec_board != firmware.board {
            panic!("file board does not match ec board");
        }
    }

    {
        let mut data = vec![0; data_size];
        let size = ec.version(&mut data)?;

        let ec_version = &data[..size];
        println!("ec version: {:?}", str::from_utf8(ec_version));
    }

    // Wait for any key releases
    eprintln!("Waiting 5 seconds for all keys to be released");
    thread::sleep(Duration::new(5, 0));

    eprintln!("Sync");
    let _ = process::Command::new("sync").status();

    Ok(())
}

/// Reset the system after flashing
unsafe fn flash_reset(ec: &mut Ec<Box<dyn Access>>, mirror: bool) -> Result<(), Error> {
    eprintln!("Sync");
    let _ = process::Command::new("sync").status();

    eprintln!("System will shut off in 5 seconds");
    thread::sleep(Duration::new(5, 0));

    eprintln!("Sync");
    let _ = process::Command::new("sync").status();

    eprintln!("Resetting...");
    ec.reset(mirror)
}

unsafe fn flash_main(ec: &mut Ec<Box<dyn Access>>, path: &str) -> Result<(), Error> {
    let firmware_data = fs::read(path).unwrap();
    let firmware = Firmware::new(&firmware_data).unwrap();

    flash_prepare(ec, &firmware)?;

    let res = flash_inner(ec, &firmware, SpiTarget::Main, true);
    eprintln!("Result: {:X?}", res);

    flash_reset(ec, false)?;

    res
}

unsafe fn flash_backup(ec: &mut Ec<Box<dyn Access>>, path: &str) -> Result<(), Error> {
    let firmware_data = fs::read(path).unwrap();
    let firmware = Firmware::new(&firmware_data).unwrap();

    flash_prepare(ec, &firmware)?;

    // Librem 14v1 uses SpiTarget::BackupF2hWrite.  It used write command 0xF2
    // throughout its product lifetime, so continue to use it.
    let target = if b"purism/librem_14" == firmware.board {
        SpiTarget::BackupF2hWrite
    } else {
        SpiTarget::Backup
    };

    let res = flash_inner(ec, &firmware, target, true);
    eprintln!("Result: {:X?}", res);

    flash_reset(ec, false)?;

    res
}

unsafe fn flash_disable_mirror(ec: &mut Ec<Box<dyn Access>>) -> Result<(), Error> {
    let mut spi_bus = ec.spi(SpiTarget::Main, true)?;
    let mut spi = SpiRom::new(
        &mut spi_bus,
        StdTimeout::new(Duration::new(1, 0))
    );
    let sector_size = spi.sector_size();

    // Read the signature sector - verify that the signature is where we expect
    // before writing to it.  (We always put the signature at 0x40 now, but the
    // EC supports other schemes, so we don't want to corrupt a future ROM that
    // moved it somewhere else - a newer ectool would be needed.)
    let mut sig_sector = vec![0xFF; sector_size];
    let count = spi.read_at(0, &mut sig_sector)?;
    if count != sector_size {
        eprintln!("\ncount {} did not match sector size {}", count, sector_size);
        return Err(Error::Verify);
    }

    // Check the signature.  The 11th-12th and 14th-16th bytes are not checked
    // (11th-12th: optional CRC, 14th: mirror size, 15th-16th: optional code
    // address).
    if ! (sig_sector[0x40] == 0xA5 && sig_sector[0x41] == 0xA5 &&
        sig_sector[0x42] == 0xA5 && sig_sector[0x43] == 0xA5 &&
        sig_sector[0x44] == 0xA5 && sig_sector[0x45] == 0xA5 &&
        /* 7th byte lowest bit indicates eSPI/LPC, just check top 7 bits */
        (sig_sector[0x46] & 0xFE == 0xA4) &&
        /* 8th byte is flags.  Bit 5 (mirror) must be 0 */
        (sig_sector[0x47] & 0x20 == 0x00) &&
        sig_sector[0x48] == 0x85 && sig_sector[0x49] == 0x12 &&
        sig_sector[0x4C] == 0xAA) {
        // We don't understand the signature, a newer ectool is needed for a ROM
        // doing something else with the signature.
        eprintln!("\nCould not find existing ROM's signature");
        eprintln!("Check if a newer ectool is available");
        eprintln!("Signature: {:X?}", &sig_sector[0x40..0x4F]);
        return Err(Error::Verify);
    }

    // Disable mirror by setting the mirror size to 0.  We don't have to erase
    // the sector to write this, which is important so the firmware will
    // continue to work even if this is interrupted.
    sig_sector[0x4D] = 0;
    let count = spi.write_at(0, &sig_sector)?;
    if count != sector_size {
        eprintln!("\nWrite count {} did not match sector size {}", count, sector_size);
        return Err(Error::Verify);
    }

    // Verify the signature sector
    let mut sig_verify = vec![0xFF; sector_size];
    let count = spi.read_at(0, &mut sig_verify)?;
    if count != sector_size {
        eprintln!("\nRead count {} did not match sector size {}", count, sector_size);
        return Err(Error::Verify);
    }

    for i in 0..sig_sector.len() {
        if sig_sector[i] != sig_verify[i] {
            eprintln!("Failed to disable mirror: {:X} is {:X} instead of {:X}", i, sig_sector[i], sig_verify[i]);
            return Err(Error::Verify);
        }
    }

    eprintln!("Successfully disabled mirror");

    Ok(())
}

/// Flash a device with both e-flash and SPI backup flash, using the hardware
/// mirror to copy the backup to e-flash after writing.  This method is
/// resilient to interruptions during flash, the system won't be bricked.
/// - If the write to disable hardware mirror is interrupted, the firmware on
///   e-flash remains valid.  The backup hasn't been touched yet, so even if the
///   mirror size gets an indeterminate value, both flashes are otherwise
///   identical.
/// - If the backup write is interrupted, the e-flash remains valid until
///   another flash occurs.  (And the firmware on e-flash definitely works,
///   since it had to be booted to do this.)
/// - If the hardware mirror operation is interrupted, hardware mirror occurs
///   again at the next POR.
unsafe fn flash_mirror(ec: &mut Ec<Box<dyn Access>>, path: &str) -> Result<(), Error> {
    let firmware_data = fs::read(path).unwrap();
    let firmware = Firmware::new(&firmware_data).unwrap();

    flash_prepare(ec, &firmware)?;

    // Disable mirror on the e-flash signature, so if the backup flash is
    // interrupted the EC will continue to use e-flash
    let res = flash_disable_mirror(ec);
    // At this point the EC has entered the scratch ROM, so even if
    // flash_disable_mirror failed, we still have to reset.  The ectool can't
    // connect to the EC again once it is already in the scratch ROM.

    // Flash the backup ROM if disabling mirror succeeded
    let res = match res {
        Ok(()) => {
            flash_inner(ec, &firmware, SpiTarget::Backup, true)
        },
        Err(_) => res
    };
    eprintln!("Result: {:X?}", res);

    // Reset, and trigger a mirror from backup to e-flash.  This re-enables
    // mirror by mirroring the new signature.
    flash_reset(ec, true)?;

    res
}

unsafe fn info(ec: &mut Ec<Box<dyn Access>>) -> Result<(), Error> {
    let data_size = ec.access().data_size();

    {
        print!("board: ");
        let mut data = vec![0; data_size];
        let size = ec.board(&mut data)?;
        for &b in data[..size].iter() {
            print!("{}", b as char);
        }
        println!();
    }

    {
        print!("version: ");
        let mut data = vec![0; data_size];
        let size = ec.version(&mut data)?;
        for &b in data[..size].iter() {
            print!("{}", b as char);
        }
        println!();
    }

    Ok(())
}

unsafe fn matrix(ec: &mut Ec<Box<dyn Access>>) -> Result<(), Error> {
    let data_size = ec.access().data_size();

    let mut data = vec![0; data_size];
    ec.matrix_get(&mut data)?;
    let rows = *data.get(0).unwrap_or(&0);
    let cols = *data.get(1).unwrap_or(&0);
    let mut byte = 2;
    let mut bit = 0;
    for _row in 0..rows {
        for _col in 0..cols {
            if (data.get(byte).unwrap_or(&0) & (1 << bit)) != 0 {
                print!("#");
            } else {
                print!("-");
            }

            bit += 1;
            if bit >= 8 {
                byte += 1;
                bit = 0;
            }
        }
        println!();
    }

    Ok(())
}

unsafe fn field_log(ec: &mut Ec<Box<dyn Access>>, current: bool) -> Result<(), Error> {
    let mut field_log = vec![0; 128];
    ec.field_log_get(current, &mut field_log)?;

    println!("raw:");
    let mut line_bytes = 0;
    for b in field_log {
        print!(" {:02X?}", b);
        line_bytes += 1;
        if line_bytes == 16 {
            println!();
            line_bytes = 0;
        }
    }

    Ok(())
}

fn jack_detect(ec: &mut Ec<Box<dyn Access>>, enable: bool) -> Result<(), Error> {
    ec.jack_detect_enable(enable)?;
    Ok(())
}

unsafe fn print(ec: &mut Ec<Box<dyn Access>>, message: &[u8]) -> Result<(), Error> {
    ec.print(message)?;

    Ok(())
}

unsafe fn debug_cmd_misc(ec: &mut Ec<Box<dyn Access>>, cmd: &str) -> Result<(), Error> {
    let component = 0u8; // ComponentMisc, debug_cmd.c
    match cmd {
        "freeze" => ec.debug_cmd(component, 0),
        "shutoff" => ec.debug_cmd(component, 1),
        _ => Err(Error::Verify),
    }
}

unsafe fn debug_cmd_charger(ec: &mut Ec<Box<dyn Access>>, cmd: &str) -> Result<(), Error> {
    let component = 1u8; // ComponentCharger, debug_cmd.c
    match cmd {
        "inhibit" => ec.debug_cmd(component, 0),
        "expect_inhibit" => ec.debug_cmd(component, 1),
        "halve_current" => ec.debug_cmd(component, 2),
        "dump_state" => ec.debug_cmd(component, 3),
        _ => Err(Error::Verify),
    }
}

unsafe fn debug_cmd_debug_log(ec: &mut Ec<Box<dyn Access>>, cmd: &str) -> Result<(), Error> {
    let component = 2u8; // ComponentDebugLog, debug_cmd.c
    match cmd {
        "check_fast_decimal" => ec.debug_cmd(component, 0),
        "check_fast_hexadecimal" => ec.debug_cmd(component, 1),
        _ => Err(Error::Verify),
    }
}

unsafe fn debug_cmd_battery(ec: &mut Ec<Box<dyn Access>>, cmd: &str) -> Result<(), Error> {
    let component = 3u8; // ComponentBattery, debug_cmd.c
    match cmd {
        "show_state" => ec.debug_cmd(component, 0),
        _ => Err(Error::Verify),
    }
}

unsafe fn debug_cmd(mut ec: &mut Ec<Box<dyn Access>>, component: &str, cmd: &str) -> Result<(), Error> {
    match component {
        "misc" => debug_cmd_misc(&mut ec, cmd),
        "charger" => debug_cmd_charger(&mut ec, cmd),
        "debug_log" => debug_cmd_debug_log(&mut ec, cmd),
        "battery" => debug_cmd_battery(&mut ec, cmd),
        _ => Err(Error::Verify),
    }
}

unsafe fn fan_get(ec: &mut Ec<Box<dyn Access>>, index: u8) -> Result<(), Error> {
    let duty = ec.fan_get(index)?;
    println!("{}", duty);

    Ok(())
}

unsafe fn fan_set(ec: &mut Ec<Box<dyn Access>>, index: u8, duty: u8) -> Result<(), Error> {
    ec.fan_set(index, duty)
}

unsafe fn keymap_get(ec: &mut Ec<Box<dyn Access>>, layer: u8, output: u8, input: u8) -> Result<(), Error> {
    let value = ec.keymap_get(layer, output, input)?;
    println!("{:04X}", value);

    Ok(())
}

unsafe fn keymap_set(ec: &mut Ec<Box<dyn Access>>, layer: u8, output: u8, input: u8, value: u16) -> Result<(), Error> {
    ec.keymap_set(layer, output, input, value)
}

fn validate_from_str<T: FromStr>(s: String) -> Result<(), String>
    where T::Err: Display {
    s.parse::<T>()
        .and(Ok(()))
        .map_err(|err| format!("{}", err))
}

fn parse_color(s: &str) -> Result<(u8, u8, u8), String> {
    let r = u8::from_str_radix(&s[0..2], 16);
    let g = u8::from_str_radix(&s[2..4], 16);
    let b = u8::from_str_radix(&s[4..6], 16);
    match (r, g, b) {
        (Ok(r), Ok(g), Ok(b)) if s.len() == 6 => Ok((r, g, b)),
        _ => Err(format!("Invalid color '{}'", s)),
    }
}

fn validate_field_log_which(s: String) -> Result<(), String> {
    match s.as_str() {
        "current" | "failed" => Ok(()),
        _ => Err(format!("Expected 'current' or 'failed' instead of '{}'", s))
    }
}

fn main() {
    let matches = App::new("system76_ectool")
        .setting(AppSettings::SubcommandRequired)
        .arg(Arg::with_name("access")
            .long("access")
            .possible_values(&["lpc-linux", "lpc-sim", "hid"])
            .default_value("lpc-linux")
        )
        .subcommand(SubCommand::with_name("probe"))
        .subcommand(SubCommand::with_name("console"))
        .subcommand(SubCommand::with_name("fan")
            .arg(Arg::with_name("index")
                .validator(validate_from_str::<u8>)
                .required(true)
            )
            .arg(Arg::with_name("duty")
                .validator(validate_from_str::<u8>)
            )
        )
        .subcommand(SubCommand::with_name("flash")
            .arg(Arg::with_name("path")
                .required(true)
            )
        )
        .subcommand(SubCommand::with_name("flash_backup")
            .arg(Arg::with_name("path")
                .required(true)
            )
        )
        .subcommand(SubCommand::with_name("flash_mirror")
            .arg(Arg::with_name("path")
                .required(true)
            )
        )
        .subcommand(SubCommand::with_name("info"))
        .subcommand(SubCommand::with_name("keymap")
            .arg(Arg::with_name("layer")
                .validator(validate_from_str::<u8>)
                .required(true)
            )
            .arg(Arg::with_name("output")
                .validator(validate_from_str::<u8>)
                .required(true)
            )
            .arg(Arg::with_name("input")
                .validator(validate_from_str::<u8>)
                .required(true)
            )
            .arg(Arg::with_name("value"))
        )
        .subcommand(SubCommand::with_name("led_color")
            .arg(Arg::with_name("index")
                .validator(validate_from_str::<u8>)
                .required(true)
            )
            .arg(Arg::with_name("value")
                .validator(|x| parse_color(&x).and(Ok(())))
            )
        )
        .subcommand(SubCommand::with_name("led_value")
            .arg(Arg::with_name("index")
                .validator(validate_from_str::<u8>)
                .required(true)
            )
            .arg(Arg::with_name("value")
                .validator(validate_from_str::<u8>)
            )
        )
        .subcommand(SubCommand::with_name("led_mode")
            .arg(Arg::with_name("layer")
                .validator(validate_from_str::<u8>)
                .required(true)
            )
            .arg(Arg::with_name("mode")
                .validator(validate_from_str::<u8>)
                .requires("speed")
            )
            .arg(Arg::with_name("speed")
                .validator(validate_from_str::<u8>)
            )
        )
        .subcommand(SubCommand::with_name("led_save"))
        .subcommand(SubCommand::with_name("matrix"))
        .subcommand(SubCommand::with_name("field_log")
            .arg(Arg::with_name("which")
                .help("Whether to get the current (default) or last failed log")
                .long_help(
"Get the current EC log if which = \"current\" or not specified.
With which = \"failed\", get the log saved when the last EC failure occurred.
The EC detects some types of failures automatically, and you can indicate a
failure with Fn+X to save the log (even if the OS is frozen or shut down).")
                .validator(validate_field_log_which)
            )
        )
        .subcommand(SubCommand::with_name("print")
            .arg(Arg::with_name("message")
                .required(true)
                .multiple(true)
            )
        )
        .subcommand(SubCommand::with_name("jack_detect")
            .arg(Arg::with_name("enable")
                .validator(validate_from_str::<bool>)
                .required(true)
            )
        )
        .subcommand(SubCommand::with_name("debug_cmd")
            .arg(Arg::with_name("component").required(true))
            .arg(Arg::with_name("command").required(true))
        )
        .get_matches();

    let get_ec = || -> Result<_, Error> {
        unsafe {
            match matches.value_of("access").unwrap() {
                "lpc-linux" => {
                    let access = AccessLpcLinux::new(Duration::new(1, 0))?;
                    Ok(Ec::new(access)?.into_dyn())
                },
                "lpc-sim" => {
                    let access = AccessLpcSim::new(Duration::new(1, 0))?;
                    Ok(Ec::new(access)?.into_dyn())
                },
                "hid" => {
                    let api = HidApi::new()?;
                    for info in api.device_list() {
                        match (info.vendor_id(), info.product_id(), info.interface_number()) {
                            // System76 launch_1
                            (0x3384, 0x0001, 1) => {
                                let device = info.open_device(&api)?;
                                let access = AccessHid::new(device, 10, 100)?;
                                return Ok(Ec::new(access)?.into_dyn());
                            }
                            _ => {},
                        }
                    }
                    Err(hidapi::HidError::OpenHidDeviceError.into())
                }
                _ => unreachable!(),
            }
        }
    };
    let mut ec = match get_ec() {
        Ok(ec) => ec,
        Err(err) => {
            eprintln!("failed to connect to EC: {:X?}", err);
            process::exit(1);
        }
    };

    match matches.subcommand() {
        ("probe", Some(_sub_m)) => match { probe(&mut ec) } {
            Ok(()) => (),
            Err(err) => {
                eprintln!("failed to probe: {:X?}", err);
                process::exit(1);
            },
        },
        ("console", Some(_sub_m)) => match unsafe { console(&mut ec) } {
            Ok(()) => (),
            Err(err) => {
                eprintln!("failed to read console: {:X?}", err);
                process::exit(1);
            },
        },
        ("fan", Some(sub_m)) => {
            let index = sub_m.value_of("index").unwrap().parse::<u8>().unwrap();
            let duty_opt = sub_m.value_of("duty").map(|x| x.parse::<u8>().unwrap());
            match duty_opt {
                Some(duty) => match unsafe { fan_set(&mut ec, index, duty) } {
                    Ok(()) => (),
                    Err(err) => {
                        eprintln!("failed to set fan {} to {}: {:X?}", index, duty, err);
                        process::exit(1);
                    },
                },
                None => match unsafe { fan_get(&mut ec, index) } {
                    Ok(()) => (),
                    Err(err) => {
                        eprintln!("failed to get fan {}: {:X?}", index, err);
                        process::exit(1);
                    },
                },
            }
        },
        ("flash", Some(sub_m)) => {
            let path = sub_m.value_of("path").unwrap();
            match unsafe { flash_main(&mut ec, &path) } {
                Ok(()) => (),
                Err(err) => {
                    eprintln!("failed to flash '{}': {:X?}", path, err);
                    process::exit(1);
                },
            }
        },
        ("flash_backup", Some(sub_m)) => {
            let path = sub_m.value_of("path").unwrap();
            match unsafe { flash_backup(&mut ec, &path) } {
                Ok(()) => (),
                Err(err) => {
                    eprintln!("failed to flash '{}': {:X?}", path, err);
                    process::exit(1);
                },
            }
        },
        ("flash_mirror", Some(sub_m)) => {
            let path = sub_m.value_of("path").unwrap();
            match unsafe { flash_mirror(&mut ec, &path) } {
                Ok(()) => (),
                Err(err) => {
                    eprintln!("failed to flash '{}': {:X?}", path, err);
                    process::exit(1);
                },
            }
        },
        ("info", Some(_sub_m)) => match unsafe { info(&mut ec) } {
            Ok(()) => (),
            Err(err) => {
                eprintln!("failed to read info: {:X?}", err);
                process::exit(1);
            },
        },
        ("keymap", Some(sub_m)) => {
            let layer = sub_m.value_of("layer").unwrap().parse::<u8>().unwrap();
            let output = sub_m.value_of("output").unwrap().parse::<u8>().unwrap();
            let input = sub_m.value_of("input").unwrap().parse::<u8>().unwrap();
            match sub_m.value_of("value") {
                Some(value_str) => match u16::from_str_radix(value_str.trim_start_matches("0x"), 16) {
                    Ok(value) => match unsafe { keymap_set(&mut ec, layer, output, input, value) } {
                        Ok(()) => (),
                        Err(err) => {
                            eprintln!("failed to set keymap {}, {}, {} to {}: {:X?}", layer, output, input, value, err);
                            process::exit(1);
                        },
                    },
                    Err(err) => {
                        eprintln!("failed to parse value: '{}': {}", value_str, err);
                        process::exit(1);
                    }
                },
                None => match unsafe { keymap_get(&mut ec, layer, output, input) } {
                    Ok(()) => (),
                    Err(err) => {
                        eprintln!("failed to get keymap {}, {}, {}: {:X?}", layer, output, input, err);
                        process::exit(1);
                    },
                },
            }
        },
        ("led_color", Some(sub_m)) => {
            let index = sub_m.value_of("index").unwrap().parse::<u8>().unwrap();
            let value = sub_m.value_of("value");
            if let Some(value) = value {
                let (r, g, b) = parse_color(value).unwrap();
                match unsafe { ec.led_set_color(index, r, g, b) } {
                    Ok(()) => (),
                    Err(err) => {
                        eprintln!("failed to set color {}: {:X?}", value, err);
                        process::exit(1);
                    },
                }
            } else {
                match unsafe { ec.led_get_color(index) } {
                    Ok((r, g, b)) => println!("{:02x}{:02x}{:02x}", r, g, b),
                    Err(err) => {
                        eprintln!("failed to get color: {:X?}", err);
                        process::exit(1);
                    },
                }
            }
        },
        ("led_value", Some(sub_m)) => {
            let index = sub_m.value_of("index").unwrap().parse::<u8>().unwrap();
            let value = sub_m.value_of("value").map(|x| x.parse::<u8>().unwrap());
            if let Some(value) = value {
                match unsafe { ec.led_set_value(index, value) } {
                    Ok(()) => (),
                    Err(err) => {
                        eprintln!("failed to set value {}: {:X?}", value, err);
                        process::exit(1);
                    },
                }
            } else {
                match unsafe { ec.led_get_value(index) } {
                    Ok((value, max)) => {
                        println!("value: {}", value);
                        println!("max: {}", max);
                    },
                    Err(err) => {
                        eprintln!("failed to get value: {:X?}", err);
                        process::exit(1);
                    },
                }
            }
        },
        ("led_mode", Some(sub_m)) => {
            let layer = sub_m.value_of("layer").unwrap().parse::<u8>().unwrap();
            let mode = sub_m.value_of("mode").map(|x| x.parse::<u8>().unwrap());
            let speed = sub_m.value_of("speed").map(|x| x.parse::<u8>().unwrap());
            if let (Some(mode), Some(speed)) = (mode, speed) {
                match unsafe { ec.led_set_mode(layer, mode, speed) } {
                    Ok(()) => (),
                    Err(err) => {
                        eprintln!("failed to set layer {} mode {} at speed {}: {:X?}", layer, mode, speed, err);
                        process::exit(1);
                    },
                }
            } else {
                match unsafe { ec.led_get_mode(layer) } {
                    Ok((mode, speed)) => {
                        println!("mode: {}", mode);
                        println!("speed: {}", speed);
                    },
                    Err(err) => {
                        eprintln!("failed to get mode for layer {}: {:X?}", layer, err);
                        process::exit(1);
                    },
                }
            }
        },
        ("led_save", Some(_sub_m)) => match unsafe { ec.led_save() } {
            Ok(()) => (),
            Err(err) => {
                eprintln!("failed to save LED settings: {:X?}", err);
                process::exit(1);
            },
        },
        ("matrix", Some(_sub_m)) => match unsafe { matrix(&mut ec) } {
            Ok(()) => (),
            Err(err) => {
                eprintln!("failed to read matrix: {:X?}", err);
                process::exit(1);
            },
        },
        ("field_log", Some(_sub_m)) => match unsafe {
            let current = match _sub_m.value_of("which") {
                None => true,
                Some("failed") => false,
                _ => true
            };
            field_log(&mut ec, current)
        } {
            Ok(()) => (),
            Err(err) => {
                eprintln!("failed to read field log: {:X?}", err);
                process::exit(1);
            },
        },
        ("print", Some(sub_m)) => for arg in sub_m.values_of("message").unwrap() {
            let mut arg = arg.to_owned();
            arg.push('\n');
            match unsafe { print(&mut ec, &arg.as_bytes()) } {
                Ok(()) => (),
                Err(err) => {
                    eprintln!("failed to print '{}': {:X?}", arg, err);
                    process::exit(1);
                },
            }
        },
        ("jack_detect", Some(sub_m)) => match {
            jack_detect(&mut ec,
                sub_m.value_of("enable").unwrap().parse::<bool>().unwrap())
        } {
            Ok(()) => (),
            Err(err) => {
                eprintln!("failed to set jack detect: {:X?}", err);
                process::exit(1);
            },
        }
        ("debug_cmd", Some(_sub_m)) => match unsafe {
            debug_cmd(&mut ec, _sub_m.value_of("component").unwrap(),
                _sub_m.value_of("command").unwrap())
        } {
            Ok(()) => (),
            Err(err) => {
                eprintln!("failed to invoke debug command: {:X?}", err);
                process::exit(1);
            },
        },
        _ => unreachable!()
    }
}
