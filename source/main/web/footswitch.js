// The effect footswitches: which switch, what it controls, and its two values
const SWITCH_GROUPS = [
    { prefix: 'INTFS', list: 'direct_effects', count: 4, inputs: 8 },
    { prefix: 'EXTFS', list: 'external_effects', count: 8, inputs: 16 }
];
const SWITCH_UNUSED = 255;
const MIDI_MAX = 127;

function findFunctionValues(controlChange) {
    return Object.values(TONEX_FUNCTIONS).flat().find(([number]) => number === controlChange)?.[2];
}

function createOptions(options, selected) {
    return options.map(([value, name]) => new Option(name, value, false, Number(value) === selected));
}

function createSelect(label, children) {
    const select = document.createElement('select');
    select.ariaLabel = translate(label);
    select.append(...children);
    return select;
}

function createSwitchSelect(inputs, selected) {
    const numbers = Array.from({ length: inputs }, (_, i) => [i, translate('{0}번 스위치', i + 1)]);
    return createSelect('풋스위치 번호', createOptions([[SWITCH_UNUSED, translate('사용 안 함')], ...numbers], selected));
}

function createFunctionSelect(selected) {
    return createSelect('MIDI CC 기능', Object.entries(TONEX_FUNCTIONS).map(([name, functions]) => {
        const group = document.createElement('optgroup');
        group.label = name;
        group.append(...createOptions(functions, selected));
        return group;
    }));
}

// A list if the function has fixed values, else a number. Nothing for a function that is only on or off
function createValueControl(values, label, selected) {
    if (values === TOGGLE) {
        return null;
    }
    if (values) {
        return createSelect(label, createOptions(Object.entries(values), selected));
    }
    const input = document.createElement('input');
    Object.assign(input, { type: 'number', min: 0, max: MIDI_MAX, value: selected, ariaLabel: translate(label) });
    return input;
}

function fillValues(row, value1, value2) {
    const values = findFunctionValues(Number(row.querySelector('.function select').value));
    const controls = [createValueControl(values, '값 1', value1), createValueControl(values, '값 2', value2)];
    row.querySelector('.values').replaceChildren(...(controls[0] ? controls : [translate('켜기 / 끄기')]));
}

function createEffectRow(name, inputs, effect) {
    const row = document.createElement('div');
    row.className = 'effect';
    row.append(...['name', 'switch', 'function', 'values'].map(part => {
        const cell = document.createElement('div');
        cell.className = part;
        return cell;
    }));
    row.querySelector('.name').textContent = name;
    row.querySelector('.switch').append(createSwitchSelect(inputs, effect.SW));
    row.querySelector('.function').append(createFunctionSelect(effect.CC));
    row.querySelector('.function select').onchange = () => fillValues(row, 0, MIDI_MAX);
    fillValues(row, effect.V1, effect.V2);
    return row;
}

function showFootswitches(config) {
    const direct = config.DIRECT_GPIO_SWITCHES;
    if (direct) {
        const layout = document.querySelector('[data-key="FOOTSW_MODE"]');
        for (const option of [...layout.options]) {
            if (![255, 0, 1, 2].includes(Number(option.value))) option.remove();
        }
        document.getElementById('gpio_help').hidden = false;
    }
    SWITCH_GROUPS.forEach(({ prefix, list, count, inputs }) => {
        if (prefix === 'INTFS' && direct) inputs = direct;
        const rows = Array.from({ length: count }, (_, i) => {
            const get = part => config[`${prefix}_ES${i + 1}_${part}`];
            return createEffectRow(`FX${i + 1}`, inputs, { SW: get('SW'), CC: get('CC'), V1: get('V1'), V2: get('V2') });
        });
        document.getElementById(list).replaceChildren(...rows);
    });
}

function readEffectRow(row) {
    const [value1, value2] = [...row.querySelectorAll('.values select, .values input')]
        .map(control => Math.min(MIDI_MAX, Math.max(0, Math.round(Number(control.value)))));
    return {
        SW: Number(row.querySelector('.switch select').value),
        CC: Number(row.querySelector('.function select').value),
        V1: value1 ?? 0,
        V2: value2 ?? 1
    };
}

function readFootswitches() {
    return Object.fromEntries(SWITCH_GROUPS.flatMap(({ prefix, list }) =>
        [...document.getElementById(list).children].flatMap((row, i) =>
            Object.entries(readEffectRow(row)).map(([part, value]) => [`${prefix}_ES${i + 1}_${part}`, value]))));
}
