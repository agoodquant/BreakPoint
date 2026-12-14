// Run from the repository root with node tests/rig.js.
const assert = require('node:assert/strict')
const fs = require('node:fs')
const resource = name => fs.readFileSync('Unity/Assets/Resources/' + name + '.bytes')
const skin = resource('Professional')
let offset = 0
function integer() {
    const n = skin.readUInt32LE(offset)
    offset += 4
    return n
}
function scalar() {
    const n = skin.readFloatLE(offset)
    assert(Number.isFinite(n))
    offset += 4
    return n
}
const rows = integer()
for (let i = 0; i < rows; i++) assert(integer() <= 0xffffff)
for (let i = 0; i < 17 * 3; i++) scalar()
const count = integer()
assert(count > 0 && count < 65536)
const materials = []
for (let i = 0; i < count; i++) {
    for (let axis = 0; axis < 3; axis++) assert(Math.abs(scalar()) < 2)
    const row = scalar()
    assert(Number.isInteger(row) && row >= 0 && row < rows)
    materials.push(row)
    for (let j = 0; j < 2; j++) {
        const bone = scalar()
        assert(Number.isInteger(bone) && bone >= 0 && bone < 17)
    }
    const weight = scalar()
    assert(weight >= 0 && weight <= 1)
    scalar()
}
const indices = integer()
assert.equal(indices % 3, 0)
for (let i = 0; i < indices; i += 3) {
    const a = integer(), b = integer(), c = integer()
    assert(a < count && b < count && c < count)
    assert.equal(materials[a], materials[b])
    assert.equal(materials[a], materials[c])
}
assert.equal(offset, skin.length)
const clips = resource('JointClips')
assert.equal(clips.length, 227 * 18 * 12)
for (let frame = 0; frame < 227; frame++) {
    const values = Array.from({length: 54}, (_, i) => clips.readFloatLE((frame * 54 + i) * 4))
    assert(values.every(Number.isFinite))
    const distance = Math.hypot(...values.slice(45, 48).map((x, i) => x - values[48 + i]))
    assert(Math.abs(distance - .46) < .0001, 'Racket length at frame ' + frame)
}
console.log('Validated', count, 'vertices,', indices / 3, 'triangles, 227 marker sets')
