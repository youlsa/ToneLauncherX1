// Same order as in midi_actions.c
const MIDI_ACTION_FIRST = 200;
const MIDI_ACTIONS = ['사용 안 함', '다음 프리셋', '이전 프리셋', 'Boost 켜고 끄기', 'Scene 1 (Rhythm)', 'Scene 2 (Lead)', 'Scene 3 (Solo)',
    'Bypass 켜고 끄기', 'Tap Tempo', 'Gate 켜고 끄기', 'Comp 켜고 끄기', 'Mod 켜고 끄기', 'Delay 켜고 끄기', 'Reverb 켜고 끄기'];

const isMidiAction = value => value >= MIDI_ACTION_FIRST && value < MIDI_ACTION_FIRST + MIDI_ACTIONS.length;

// The order of the presets, and which preset each MIDI program change number selects
const presets = { names: [], order: [], colors: [], pcMap: [], notes: [], savedNotes: [] };
const NOTE_MAX_BYTES = 63;

function getPresetName(preset) {
    return presets.names[preset] || `${preset + 1}`;
}

function movePreset(order, from, to) {
    const moved = [...order];
    moved.splice(to, 0, ...moved.splice(from, 1));
    return moved;
}

// How many presets one bank of a footswitch layout such as "1x4" or "2x5B" has. 0 if it has no banks
function countPresetsPerBank(layout) {
    const [, rows, columns, type] = /^(\d)x(\d)(A|B)?/.exec(layout) || [];
    if (rows !== '1' || columns === '2') {
        return 0;
    }
    return rows * columns - (type === 'B' ? 2 : 0);
}

function getBankSize() {
    const direct = !document.getElementById('gpio_help').hidden;
    const layouts = direct ? ['FOOTSW_MODE', 'EXTFS_PS_LAYOUT'] : ['EXTFS_PS_LAYOUT', 'FOOTSW_MODE'];
    const sizes = layouts
        .map(key => document.querySelector(`[data-key=${key}]`).selectedOptions[0]?.text ?? '')
        .map(countPresetsPerBank);
    return sizes.find(size => size > 0) ?? 0;
}

function createMoveButton(text, label, from, to) {
    const button = document.createElement('button');
    Object.assign(button, { type: 'button', textContent: text, ariaLabel: translate(label), disabled: to < 0 || to >= presets.order.length });
    button.onclick = () => {
        presets.order = movePreset(presets.order, from, to);
        drawPresetOrder();
    };
    return button;
}

function createOrderRow(preset, position) {
    const row = document.createElement('li');
    const name = document.createElement('span');
    name.textContent = getPresetName(preset);
    row.style.setProperty('--color', presets.colors[preset]);
    row.append(name, createMoveButton('↑', '위로', position, position - 1), createMoveButton('↓', '아래로', position, position + 1));
    return row;
}

function drawPresetOrder() {
    const bankSize = getBankSize();
    const rows = presets.order.flatMap((preset, position) => {
        const row = createOrderRow(preset, position);
        if (bankSize === 0 || position % bankSize !== 0) {
            return [row];
        }
        const bank = document.createElement('li');
        bank.className = 'bank';
        bank.textContent = `Bank ${position / bankSize + 1}`;
        return [bank, row];
    });
    document.getElementById('preset_order').replaceChildren(...rows);
}

function createOptionGroup(label, options) {
    const group = document.createElement('optgroup');
    group.label = translate(label);
    group.append(...options);
    return group;
}

function drawPcMap() {
    const cells = presets.pcMap.map((preset, number) => {
        const label = document.createElement('label');
        const select = document.createElement('select');
        select.append(
            createOptionGroup('프리셋', Array.from({ length: maxPresets }, (_, i) => new Option(getPresetName(i), i))),
            createOptionGroup('기능', MIDI_ACTIONS.map((name, i) => new Option(translate(name), MIDI_ACTION_FIRST + i))));
        select.value = preset;
        select.onchange = () => { presets.pcMap = presets.pcMap.with(number, Number(select.value)); };
        label.append(`${number}`, select);
        return label;
    });
    document.getElementById('pc_map').replaceChildren(...cells);
}

function drawPresets() {
    drawPresetOrder();
    drawPcMap();
    drawNotes();
}

function createNoteRow(note, preset) {
    const row = document.createElement('label');
    const name = document.createElement('span');
    const input = document.createElement('input');
    row.className = 'row';
    name.textContent = getPresetName(preset);
    Object.assign(input, { type: 'text', value: note, maxLength: NOTE_MAX_BYTES });
    input.oninput = () => { presets.notes = presets.notes.with(preset, input.value); };
    row.append(name, input);
    return row;
}

function drawNotes() {
    document.getElementById('preset_notes').replaceChildren(...presets.notes.map(createNoteRow));
}

function showNotes(data) {
    presets.notes = data.TEXTS;
    presets.savedNotes = data.TEXTS;
    drawNotes();
}

// only these are sent, so that a note that was written on the LCD meanwhile stays
function findChangedNotes(notes, savedNotes) {
    return notes.map((note, preset) => ({ PRESET: preset, TEXT: note.trim() })).filter(({ PRESET, TEXT }) => TEXT !== savedNotes[PRESET]);
}

function saveNotes() {
    if (!isReady()) {
        return;
    }
    const changed = findChangedNotes(presets.notes, presets.savedNotes);
    const tooLong = changed.find(note => countBytes(note.TEXT) > NOTE_MAX_BYTES);
    if (tooLong) {
        setToast(translate('메모 길이 초과: {0}\n(한글 21자까지)', getPresetName(tooLong.PRESET)));
        return;
    }
    changed.forEach(note => sendWS({ CMD: 'SETNOTE', ...note }));
    presets.savedNotes = presets.notes.map(note => note.trim());
    setToast('메모 저장 완료');
}

function savePresetOrder() {
    if (isReady()) {
        sendWS({ CMD: 'SETPRESETORDER', PRESET_ORDER: presets.order });
        setToast('프리셋 순서 저장 완료');
    }
}

function savePcMap() {
    if (isReady()) {
        sendWS({ CMD: 'SETPCMAP', MAP: presets.pcMap });
        setToast('PC 맵 저장 완료');
    }
}

function resetPcMap() {
    presets.pcMap = presets.pcMap.map((_, number) => Math.min(number, maxPresets - 1));
    drawPcMap();
}
