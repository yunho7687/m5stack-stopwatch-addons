#!/bin/bash
# Makes StopWatch Mic the sound input of this Mac, for every app that follows the system input.
# Double-click it while Talk is open on the watch. It installs nothing.
osascript -l JavaScript - "${1:-StopWatch Mic}" <<'JS'
ObjC.import('CoreAudio');
ObjC.import('Foundation');

const System = 1;

const code = (text) => [...text].reduce((value, c) => value * 256 + c.charCodeAt(0), 0);

function address(selector, scope) {
    const data = $.NSMutableData.dataWithLength(12);
    const field = Ref('unsigned int');
    [code(selector), code(scope), 0].forEach((value, i) => {
        field[0] = value;
        data.replaceBytesInRangeWithBytes($.NSMakeRange(4 * i, 4), field);
    });
    return data.mutableBytes;
}

function bind(name, result) {
    ObjC.bindFunction(name, ['int', ['unsigned int', 'void *', 'unsigned int', 'void *', ...result]]);
}

function sizeOf(object, selector, scope) {
    bind('AudioObjectGetPropertyDataSize', ['void *']);
    const size = Ref('unsigned int');
    size[0] = 0;
    $.AudioObjectGetPropertyDataSize(object, address(selector, scope), 0, null, size);
    return size[0];
}

function numbers(object, selector) {
    const size = Ref('unsigned int');
    size[0] = sizeOf(object, selector, 'glob');
    const count = size[0] / 4;
    const data = $.NSMutableData.dataWithLength(size[0]);
    bind('AudioObjectGetPropertyData', ['void *', 'void *']);
    if ($.AudioObjectGetPropertyData(object, address(selector, 'glob'), 0, null, size, data.mutableBytes)) return [];
    const value = Ref('unsigned int');
    return Array.from({length: count}, (_, i) => {
        data.getBytesRange(value, $.NSMakeRange(4 * i, 4));
        return value[0];
    });
}

function nameOf(device) {
    const size = Ref('unsigned int');
    size[0] = 8;
    const name = Ref();
    bind('AudioObjectGetPropertyData', ['void *', 'id *']);
    return $.AudioObjectGetPropertyData(device, address('lnam', 'glob'), 0, null, size, name) ? '' : ObjC.unwrap(name[0]);
}

function run(args) {
    const wanted = args[0];
    const device = numbers(System, 'dev#').find((id) => nameOf(id) === wanted && sizeOf(id, 'stm#', 'inpt') > 0);
    if (!device) return `${wanted} was not found. Open Talk on the watch, then run this again.`;

    const value = Ref('unsigned int');
    value[0] = device;
    bind('AudioObjectSetPropertyData', ['unsigned int', 'void *']);
    $.AudioObjectSetPropertyData(System, address('dIn ', 'glob'), 0, null, 4, value);
    delay(0.3);
    return numbers(System, 'dIn ')[0] === device ? `The sound input is now ${wanted}.`
                                                 : `macOS did not accept ${wanted}. Choose it in System Settings > Sound > Input.`;
}
JS
