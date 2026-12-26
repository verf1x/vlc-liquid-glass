// Regenerate with Node.js and @resvg/resvg-js 2.6.2.
const fs = require('node:fs');
const { Resvg } = require('@resvg/resvg-js');
const svg = fs.readFileSync(__dirname + '/cone.svg');
const sizes = [16, 20, 24, 32, 40, 48, 64, 96, 128, 256];
const table = Buffer.alloc(6 + sizes.length * 16);
table.writeUInt16LE(1, 2);
table.writeUInt16LE(sizes.length, 4);
let offset = table.length;
const images = sizes.map((size, index) => {
    const png = new Resvg(svg, {fitTo: {mode: 'width', value: size}}).render().asPng();
    const pos = 6 + 16 * index;
    table[pos] = table[pos + 1] = size % 256;
    table.writeUInt16LE(1, pos + 4);
    table.writeUInt16LE(32, pos + 6);
    table.writeUInt32LE(png.length, pos + 8);
    table.writeUInt32LE(offset, pos + 12);
    offset += png.length;
    return png;
});
fs.writeFileSync(__dirname + '/../assets/liquid-glass.ico', Buffer.concat([table, ...images]));
fs.writeFileSync(__dirname + '/cone.png', images.at(-1));
