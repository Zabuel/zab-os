//! Analyse des fichiers .bin et preparation de ce qui sera ecrit. Aucun acces serie.

pub const PARTITION_TABLE_OFFSET: usize = 0x8000;
const CHIP_ID_ESP32S3: u16 = 9;
const APP_DESC_MAGIC: [u8; 4] = [0x32, 0x54, 0xCD, 0xAB];

const TYPE_APP: u8 = 0x00;
const TYPE_DATA: u8 = 0x01;
const SUB_FACTORY: u8 = 0x00;
const SUB_OTA_0: u8 = 0x10;
const SUB_TEST: u8 = 0x20; // utilise par M5Launcher pour lui-meme
const SUB_OTADATA: u8 = 0x00;

#[derive(Debug, Clone, PartialEq)]
pub struct Partition {
    pub name: String,
    pub kind: u8,
    pub subtype: u8,
    pub offset: u32,
    pub size: u32,
}

impl Partition {
    pub fn type_name(&self) -> String {
        match (self.kind, self.subtype) {
            (TYPE_APP, SUB_FACTORY) => "app factory".into(),
            (TYPE_APP, SUB_TEST) => "app test".into(),
            (TYPE_APP, s) if (0x10..=0x1F).contains(&s) => format!("app ota_{}", s - 0x10),
            (TYPE_DATA, SUB_OTADATA) => "boot selection".into(),
            (TYPE_DATA, _) => "data".into(),
            (k, s) => format!("{k:#04x}/{s:#04x}"),
        }
    }
}

pub fn parse_partitions(table: &[u8]) -> Vec<Partition> {
    table
        .chunks_exact(32)
        .take_while(|e| e[0] == 0xAA && e[1] == 0x50)
        .map(|e| Partition {
            kind: e[2],
            subtype: e[3],
            offset: u32::from_le_bytes(e[4..8].try_into().unwrap()),
            size: u32::from_le_bytes(e[8..12].try_into().unwrap()),
            name: String::from_utf8_lossy(&e[12..28]).trim_end_matches('\0').to_string(),
        })
        .collect()
}

pub fn has_launcher(partitions: &[Partition]) -> bool {
    partitions.iter().any(|p| p.kind == TYPE_APP && p.subtype == SUB_TEST)
}

/// Partition lancee au demarrage quand le choix de demarrage est vierge.
fn boot_partition(partitions: &[Partition]) -> Option<&Partition> {
    let find = |sub| partitions.iter().find(|p| p.kind == TYPE_APP && p.subtype == sub);
    find(SUB_FACTORY).or_else(|| find(SUB_OTA_0))
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub enum ImageKind {
    /// Application seule (firmware.bin de PlatformIO)
    App,
    /// Image complete : bootloader, table des partitions et application
    Merged,
}

pub fn classify(data: &[u8]) -> Result<ImageKind, String> {
    if data.len() < 0x40 || data[0] != 0xE9 {
        return Err("This file is not an ESP32 firmware.".into());
    }
    if u16::from_le_bytes([data[12], data[13]]) != CHIP_ID_ESP32S3 {
        return Err("This firmware is not for the Cardputer's ESP32-S3.".into());
    }
    let table = data.get(PARTITION_TABLE_OFFSET..).unwrap_or(&[]);
    if parse_partitions(table).iter().any(|p| p.kind == TYPE_APP) {
        return Ok(ImageKind::Merged);
    }
    if data[0x20..0x24] != APP_DESC_MAGIC {
        return Err("This file is not an application (bootloader?).".into());
    }
    Ok(ImageKind::App)
}

/// bootloader.bin et partitions.bin trouves a cote du firmware
#[derive(Debug, Clone, PartialEq)]
pub struct Companions {
    pub bootloader: Vec<u8>,
    pub partitions: Vec<u8>,
}

#[derive(Debug, Clone, PartialEq)]
pub struct Write {
    pub label: &'static str,
    pub offset: u32,
    pub data: Vec<u8>,
}

#[derive(Debug, Clone, PartialEq)]
pub struct Plan {
    pub writes: Vec<Write>,
    /// Nom et taille de l'emplacement qui recoit le firmware
    pub target: (String, u32),
    pub image_size: u32,
    pub warning: String,
}

fn write(label: &'static str, offset: u32, data: &[u8]) -> Write {
    let mut data = data.to_vec();
    data.resize(data.len().next_multiple_of(4), 0xFF);
    Write { label, offset, data }
}

fn check_fits(image: &[u8], name: &str, size: u32) -> Result<(), String> {
    if image.len() as u64 > size as u64 {
        return Err(format!(
            "Firmware too large : {} bytes for {size} bytes in {name}.",
            image.len()
        ));
    }
    Ok(())
}

/// Vide le choix de demarrage pour que la partition ecrite soit lancee.
fn blank_otadata(partitions: &[Partition]) -> Option<Write> {
    partitions
        .iter()
        .find(|p| p.kind == TYPE_DATA && p.subtype == SUB_OTADATA)
        .map(|p| write("boot selection", p.offset, &vec![0xFF; p.size as usize]))
}

fn keep_launcher(image: &[u8], kind: ImageKind, device: &[Partition]) -> Result<Plan, String> {
    const HELP: &str = "Install this firmware from the Launcher (SD card or USB).";
    if kind == ImageKind::Merged {
        return Err(format!("A full image would erase M5Launcher. {HELP}"));
    }
    let slots: Vec<&Partition> = device
        .iter()
        .filter(|p| p.kind == TYPE_APP && (0x10..=0x1F).contains(&p.subtype))
        .collect();
    let [slot] = slots[..] else {
        return Err(format!(
            "M5Launcher has {} application slots, exactly one is required. {HELP}",
            slots.len()
        ));
    };
    check_fits(image, &slot.name, slot.size).map_err(|e| format!("{e} {HELP}"))?;
    Ok(Plan {
        writes: vec![write("firmware", slot.offset, image)],
        target: (slot.name.clone(), slot.size),
        image_size: image.len() as u32,
        warning: format!("M5Launcher is kept. The firmware in {} will be replaced.", slot.name),
    })
}

pub fn plan(
    image: &[u8],
    companions: Option<&Companions>,
    flash_size: u32,
    device: &[Partition],
    erase_launcher: bool,
) -> Result<Plan, String> {
    let kind = classify(image)?;
    let image_size = image.len() as u32;
    let launcher = has_launcher(device);
    let erased = if launcher {
        "M5Launcher will be ERASED, along with the current firmware."
    } else {
        "The current firmware and partition layout will be replaced."
    };

    // Par defaut M5Launcher est conserve : seul son emplacement d'application est ecrit
    if launcher && !erase_launcher {
        return keep_launcher(image, kind, device);
    }

    if kind == ImageKind::Merged {
        check_fits(image, "the flash memory", flash_size)?;
        return Ok(Plan {
            writes: vec![write("full image", 0, image)],
            target: ("entire flash memory".into(), flash_size),
            image_size,
            warning: erased.into(),
        });
    }

    if let Some(c) = companions {
        let table = parse_partitions(&c.partitions);
        let app = boot_partition(&table).ok_or("partitions.bin : no application partition.")?;
        check_fits(image, &app.name, app.size)?;
        if c.bootloader.first() != Some(&0xE9) || c.bootloader.len() > PARTITION_TABLE_OFFSET {
            return Err("Invalid bootloader.bin.".into());
        }
        if table.iter().any(|p| p.offset as u64 + p.size as u64 > flash_size as u64) {
            return Err("partitions.bin exceeds the Cardputer's memory.".into());
        }
        let mut writes = vec![
            write("bootloader", 0, &c.bootloader),
            write("partition table", PARTITION_TABLE_OFFSET as u32, &c.partitions),
        ];
        writes.extend(blank_otadata(&table));
        writes.push(write("firmware", app.offset, image));
        return Ok(Plan {
            writes,
            target: (app.name.clone(), app.size),
            image_size,
            warning: erased.into(),
        });
    }

    let app = boot_partition(device).ok_or(
        "Aucune partition application sur le Cardputer : il faut bootloader.bin et \
         partitions.bin à côté du fichier.",
    )?;
    check_fits(image, &app.name, app.size)?;
    let mut writes: Vec<Write> = blank_otadata(device).into_iter().collect();
    writes.push(write("firmware", app.offset, image));
    Ok(Plan {
        writes,
        target: (app.name.clone(), app.size),
        image_size,
        warning: format!("The contents of partition {} will be replaced.", app.name),
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    const BUILD: &str = "../firmware/.pio/build/cardputer/";
    const FLASH: u32 = 8 * 1024 * 1024;

    fn build(name: &str) -> Vec<u8> {
        std::fs::read(format!("{BUILD}{name}")).expect("build the firmware first")
    }

    fn companions() -> Companions {
        Companions { bootloader: build("bootloader.bin"), partitions: build("partitions.bin") }
    }

    fn launcher_table() -> Vec<Partition> {
        vec![Partition {
            name: "app0".into(),
            kind: TYPE_APP,
            subtype: SUB_TEST,
            offset: 0x10000,
            size: 0x150000,
        }]
    }

    #[test]
    fn real_build_is_an_app_and_installs_fully() {
        let firmware = build("firmware.bin");
        assert_eq!(classify(&firmware), Ok(ImageKind::App));
        let plan = plan(&firmware, Some(&companions()), FLASH, &launcher_table(), true).unwrap();
        let offsets: Vec<u32> = plan.writes.iter().map(|w| w.offset).collect();
        assert_eq!(offsets, [0x0, 0x8000, 0xE000, 0x10000]);
        assert_eq!(plan.target, ("app0".to_string(), 0x330000));
        assert!(plan.warning.contains("Launcher"));
    }

    #[test]
    fn launcher_is_kept_by_default() {
        let mut table = launcher_table();
        table.push(Partition {
            name: "app1".into(),
            kind: TYPE_APP,
            subtype: SUB_OTA_0,
            offset: 0x170000,
            size: 0x300000,
        });
        let plan = plan(&build("firmware.bin"), Some(&companions()), FLASH, &table, false).unwrap();
        assert_eq!(plan.writes.len(), 1);
        assert_eq!(plan.writes[0].offset, 0x170000);
    }

    #[test]
    fn launcher_without_slot_is_not_erased_by_default() {
        let firmware = build("firmware.bin");
        assert!(plan(&firmware, Some(&companions()), FLASH, &launcher_table(), false).is_err());
    }

    #[test]
    fn app_alone_never_overwrites_launcher() {
        assert!(plan(&build("firmware.bin"), None, FLASH, &launcher_table(), false).is_err());
    }

    #[test]
    fn app_alone_uses_the_device_table() {
        let table = parse_partitions(&build("partitions.bin"));
        let plan = plan(&build("firmware.bin"), None, FLASH, &table, false).unwrap();
        let offsets: Vec<u32> = plan.writes.iter().map(|w| w.offset).collect();
        assert_eq!(offsets, [0xE000, 0x10000]);
    }

    #[test]
    fn merged_image_goes_to_zero() {
        let mut merged = build("bootloader.bin");
        merged.resize(0x8000, 0xFF);
        merged.extend(build("partitions.bin"));
        merged.resize(0x10000, 0xFF);
        merged.extend(build("firmware.bin"));
        assert_eq!(classify(&merged), Ok(ImageKind::Merged));
        assert_eq!(plan(&merged, None, FLASH, &[], false).unwrap().writes[0].offset, 0);
    }

    #[test]
    fn rejects_wrong_files() {
        assert!(classify(&build("bootloader.bin")).is_err());
        assert!(classify(&build("firmware.bin")[..20]).is_err());
        assert!(classify(&[0u8; 100]).is_err());
        let mut other_chip = build("firmware.bin");
        other_chip[12] = 0;
        assert!(classify(&other_chip).is_err());
    }

    #[test]
    fn rejects_too_big() {
        let mut table = parse_partitions(&build("partitions.bin"));
        table.iter_mut().for_each(|p| p.size = p.size.min(0x1000));
        assert!(plan(&build("firmware.bin"), None, FLASH, &table, false).is_err());
    }
}
