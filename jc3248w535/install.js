// Writes the firmware to the board over USB, from the browser. Modified for the youlsa JC3248W535 build. package.py makes firmware.json and the files it names

const CHIP = 'ESP32-S3';
const FLASH_SIZE = '16MB';
const BAUD_RATE = 460800;
// the USB port of the chip itself, and the serial converter that some boards have
const PORT_FILTERS = [{ usbVendorId: 0x303a }, { usbVendorId: 0x1a86 }];
const LANGUAGE_KEY = 'language';

const TEXTS = {
    ko: {
        mismatch: '다른 모델의 펌웨어가 감지되어 중단했습니다. PCB 모델을 확인하세요.',
        incompatible: '기존 JC3248W535 설치와 파티션 구성을 확인하지 못해 업데이트를 중단했습니다. 백업과 기종을 확인하세요.',
        loading: '펌웨어 다운로드 중',
        connecting: '보드 연결 중',
        erasing: '보드 삭제 중. 최대 1분 소요',
        writing: percent => `기록 중. USB를 분리하지 마세요 (${percent}%)`,
        checking: '기록 내용 확인 중',
        done: '완료. USB를 분리한 뒤 BOOT를 누르지 말고 다시 연결하세요',
        confirmErase: '보드에 있는 설정과 Scenes를 모두 삭제하고 설치할까요?\n\n페달의 톤은 변경되지 않습니다.',
        noFirmware: '펌웨어 파일 다운로드 실패. 인터넷 연결 확인 후 새로고침하세요',
        wrongChip: '이 보드는 ESP32-S3가 아닙니다. JC3248W535 보드가 맞는지 확인하세요',
        wrongFlash: size => `보드의 저장 공간이 16MB가 아닙니다 (${size}). JC3248W535 보드가 맞는지 확인하세요`,
        damaged: '기록 내용이 원본과 불일치. 케이블 교체 후 재시도하세요',
        failed: '설치 실패. USB를 분리한 뒤 BOOT를 누른 채 다시 연결하고 재시도하세요'
    },
    en: {
        mismatch: 'Firmware for a different board detected. Check the PCB model.',
        incompatible: 'Update stopped. Could not verify a compatible JC3248W535 installation and partition layout. Check your backup and board.',
        loading: 'Downloading the firmware',
        connecting: 'Connecting to the board',
        erasing: 'Erasing the board. This can take a minute',
        writing: percent => `Writing. Don't unplug the board (${percent}%)`,
        checking: 'Checking what was written',
        done: 'Done. Unplug the board, then plug it in again without holding BOOT',
        confirmErase: 'Erase all settings and scenes on the board and install?\n\nThe tones in the pedal stay.',
        noFirmware: "Couldn't download the firmware. Check your connection and reload the page",
        wrongChip: 'This board has no ESP32-S3. Check that it is the JC3248W535',
        wrongFlash: size => `This board doesn't have 16MB of flash (${size}). Check that it is the JC3248W535`,
        damaged: "The board doesn't hold what was written. Try another cable",
        failed: 'Install failed. Unplug the board, hold BOOT while you plug it in, and try again'
    }
};

const element = id => document.getElementById(id);
const getTexts = () => TEXTS[document.documentElement.lang];

// a problem with a message for the user, any other error becomes "failed"
class InstallError extends Error {}

function showLanguage(language) {
    document.documentElement.lang = language;
}

// a link can ask for a language with ?lang=, then comes the earlier choice, then the browser
function getFirstLanguage() {
    const asked = new URLSearchParams(location.search).get('lang');
    if (Object.hasOwn(TEXTS, asked)) return asked;
    return localStorage.getItem(LANGUAGE_KEY) ?? (navigator.language.startsWith('ko') ? 'ko' : 'en');
}

function showMessage(text, style = '') {
    element('work').hidden = false;
    element('message').textContent = text;
    element('message').className = style;
}

function log(text) {
    element('log').textContent += `${text}\n`;
}

async function fetchChecked(path) {
    const response = await fetch(path, { cache: 'no-cache' }).catch(() => null);
    if (!response?.ok) {
        log(`${path}: ${response?.status ?? 'no answer'}`);
        throw new InstallError(getTexts().noFirmware);
    }
    return response;
}

async function downloadPart(part) {
    const data = new Uint8Array(await (await fetchChecked(part.path)).arrayBuffer());
    const hash = new Uint8Array(await crypto.subtle.digest('SHA-256', data));
    const text = [...hash].map(byte => byte.toString(16).padStart(2, '0')).join('');

    if (text !== part.sha256 || data.length !== part.size) {
        log(`${part.path}: wrong contents`);
        throw new InstallError(getTexts().noFirmware);
    }
    return { ...part, data };
}

async function checkBoard(loader) {
    if (loader.chip.CHIP_NAME !== CHIP) {
        throw new InstallError(getTexts().wrongChip);
    }
    const size = await loader.detectFlashSize();
    if (size !== FLASH_SIZE) {
        throw new InstallError(getTexts().wrongFlash(size));
    }
}

// Compare the project marker in both app slots. A blank S3 cannot identify its LCD over USB.
async function checkSlots(loader, firmware, isErasing) {
    const markers = [];
    for (const slot of [0x10000, 0x410000]) {
        markers.push(await loader.flashMd5sum(slot + 288, 32));
    }
    if (markers.some(marker => firmware.otherBoards.includes(marker)))
        throw new InstallError(getTexts().mismatch);
    if (!isErasing) {
        const table = firmware.parts[1];
        if (!markers.includes(firmware.marker) ||
            await loader.flashMd5sum(table.offset, table.size) !== table.md5)
            throw new InstallError(getTexts().incompatible);
    }
}

function validateManifest(firmware) {
    const offsets = [0, 0x8000, 0xd000, 0x10000, 0x810000];
    const names = ['bootloader.bin', 'partition-table.bin', 'ota_data_initial.bin', 'TonexController.bin', 'skins.bin'];
    const limits = [0x8000, 0x1000, 0x2000, 0x400000, 0x7d0000];
    if (firmware.board !== 'JC3248W535' || firmware.version !== '0.2.0-jc3248w535.1' ||
        firmware.parts.length !== offsets.length || firmware.parts.some((part, i) =>
            part.offset !== offsets[i] || !Number.isInteger(part.size) || part.size <= 0 ||
            part.size > limits[i] || part.path !== 'v0.2.0-jc3248w535.1/' + names[i]))
        throw new InstallError(getTexts().noFirmware);
}

async function writeParts(loader, parts, isErasing) {
    const total = parts.reduce((sum, part) => sum + part.data.length, 0);
    const starts = parts.map((_, index) => parts.slice(0, index).reduce((sum, part) => sum + part.data.length, 0));

    if (isErasing) {
        showMessage(getTexts().erasing);
    }
    await loader.writeFlash({
        fileArray: parts.map(part => ({ data: part.data, address: part.offset })),
        // the files already hold the right values
        flashMode: 'keep',
        flashFreq: 'keep',
        flashSize: 'keep',
        eraseAll: isErasing,
        compress: true,
        reportProgress: (index, written, size) => {
            const done = (starts[index] + parts[index].data.length * written / size) / total;
            element('progress').value = done;
            showMessage(getTexts().writing(Math.floor(done * 100)));
        }
    });

    showMessage(getTexts().checking);
    for (const part of parts) {
        if (await loader.flashMd5sum(part.offset, part.data.length) !== part.md5) {
            throw new InstallError(getTexts().damaged);
        }
    }
}

async function install(firmware, isErasing) {
    // first, as the browser only asks for a port right after a click
    const port = await navigator.serial.requestPort({ filters: PORT_FILTERS });
    let transport = null;

    try {
        showMessage(getTexts().loading);
        const [{ ESPLoader, Transport }, ...parts] = await Promise.all([import('esptool-js'), ...firmware.parts.map(downloadPart)]);

        const app = parts[3].data;
        const marker = new TextDecoder().decode(app.slice(288, 320)).replace(/\0+$/, '');
        if (app[0] !== 0xe9 || marker !== 'TXNKJC3248W535')
            throw new InstallError(getTexts().mismatch);
        showMessage(getTexts().connecting);
        transport = new Transport(port);
        const loader = new ESPLoader({ transport, baudrate: BAUD_RATE, terminal: { clean() {}, writeLine: log, write: log } });
        await loader.main();
        await checkBoard(loader);
        await checkSlots(loader, firmware, isErasing);
        await writeParts(loader, parts, isErasing);
        showMessage(getTexts().done, 'is_good');
        // it is written: a board that doesn't restart by itself does so when it is plugged in again
        await loader.after('hard_reset').catch(error => log(`${error}`));
    } finally {
        await transport?.disconnect().catch(error => log(`${error}`));
    }
}

function setButtonsEnabled(isEnabled) {
    document.querySelectorAll('[data-erase]').forEach(button => { button.disabled = !isEnabled; });
}

async function installClicked(firmware, isErasing) {
    if (!element('board').checked) return;
    if (isErasing && !confirm(getTexts().confirmErase)) {
        return;
    }

    element('board').disabled = true;
    setButtonsEnabled(false);
    // the browser asks before it closes the page
    window.onbeforeunload = event => event.preventDefault();
    element('progress').value = 0;
    element('log').textContent = '';
    try {
        await install(firmware, isErasing);
    } catch (error) {
        log(`${error}`);
        // the user closed the list of ports
        if (error.name !== 'NotFoundError') {
            showMessage(error instanceof InstallError ? error.message : getTexts().failed, 'is_bad');
        }
    } finally {
        window.onbeforeunload = null;
        element('board').checked = false;
        element('board').disabled = false;
        setButtonsEnabled(false);
    }
}

async function start() {
    showLanguage(getFirstLanguage());
    element('language').onclick = () => {
        showLanguage(document.documentElement.lang === 'ko' ? 'en' : 'ko');
        localStorage.setItem(LANGUAGE_KEY, document.documentElement.lang);
        history.replaceState(null, '', location.pathname + '?lang=' + document.documentElement.lang);
    };

    element('board').checked = false;
    if (!('serial' in navigator)) {
        element('unsupported').hidden = false;
        return;
    }

    try {
        const firmware = await (await fetchChecked('firmware.json?v=0.2.0-jc3248w535.1')).json();
        validateManifest(firmware);
        document.querySelectorAll('[data-erase]').forEach(button => {
            button.onclick = () => installClicked(firmware, button.dataset.erase === 'true');
        });
        element('board').disabled = false;
        element('board').onchange = () => setButtonsEnabled(element('board').checked);
    } catch (error) {
        log(`${error}`);
        showMessage(getTexts().noFirmware, 'is_bad');
    }
}

start();
