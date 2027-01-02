// Refresh the checked-in SPIR-V for the experimental Vulkan passes.
// Run with Node and @webgpu/glslang 0.0.15 on the module search path.
const fs = require('node:fs');
const path = require('node:path');
const glslang = require('@webgpu/glslang')();
const target = path.join(__dirname, 'spirv', 'shader_data.c');
let output = fs.readFileSync(target, 'utf8');
const newline = '\n';

function readSource(file) {
    return fs.readFileSync(path.join(__dirname, 'glsl', file), 'utf8')
        .replace(/#include "([^"]+)"/g, (_, include) => readSource(include));
}

function compile(file, name, flags = []) {
    const defines = flags.filter(Boolean).map(flag => '#define ' + flag).join('\n');
    const source = readSource(file).replace('#version 450', '#version 450\n' + defines);
    const words = glslang.compileGLSL(source, file === 'gen_vert.tmpl' ? 'vertex' : 'fragment');
    if (words[0] !== 0x07230203) throw Error('Invalid SPIR-V for ' + name);
    const bytes = Buffer.from(words.buffer, words.byteOffset, words.byteLength);
    const start = output.indexOf('const unsigned char ' + name + '[');
    const end = output.indexOf('};', start);
    if (start < 0 || end < 0) throw Error('Missing array ' + name);
    const rows = ['const unsigned char ' + name + '[' + bytes.length + '] = {'];
    for (let i = 0; i < bytes.length; i += 16) {
        const values = Array.from(bytes.subarray(i, i + 16),
            x => '0x' + x.toString(16).toUpperCase().padStart(2, '0'));
        rows.push('\t' + values.join(', ') + ',');
    }
    output = output.slice(0, start) + rows.join(newline) + newline + output.slice(end);
}

compile('ao.frag', 'ao_frag_spv');
compile('bloom.frag', 'bloom_frag_spv');
for (const fog of [false, true]) {
    const suffix = fog ? '_fog' : '';
    const fogFlag = fog ? 'USE_FOG' : '';
    compile('light_frag.tmpl', 'frag_light_line' + suffix, ['USE_LINE', fogFlag]);
    compile('light_frag.tmpl', 'frag_light' + suffix, [fogFlag]);
    for (const [mode, flag] of [['', ''], ['_ident1', 'USE_CLX_IDENT'], ['_fixed', 'USE_FIXED_COLOR']])
        compile('gen_frag.tmpl', 'frag_tx0' + mode + suffix, ['USE_ATEST', flag, fogFlag]);
    for (const [mode, flag] of [['', ''], ['_cl', 'USE_CL1'], ['_ident1', 'USE_CLX_IDENT'], ['_fixed', 'USE_FIXED_COLOR']]) {
        compile('gen_frag.tmpl', 'frag_tx1' + mode + suffix, ['USE_TX1', flag, fogFlag]);
    }
}
// Only the lit skeletal variants consume world position for blade lighting.
for (const match of output.matchAll(/const unsigned char ((vert|frag)_ghoul2_tx([012])(_cl|_fixed)?(_env)?(_fog)?)\[/g)) {
    const [, name, stage, tx, mode, env, fog] = match;
    compile('gen_' + stage + '.tmpl', name, ['USE_VBO_GHOUL2',
        tx === '0' ? (stage === 'frag' && 'USE_ATEST') : 'USE_TX' + tx, mode === '_cl' ? 'USE_CL' + tx : mode ? 'USE_FIXED_COLOR' : '',
        env && 'USE_ENV', fog && 'USE_FOG']);
}
fs.writeFileSync(target, output);
