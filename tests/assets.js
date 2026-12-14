const fs=require('fs')
const assert=require('assert')
for (const name of ['Stands','Equipment','Net','Athlete0','Athlete1']) {
    const buf=fs.readFileSync('Unity/Assets/Resources/'+name+'.bytes')
    let off=0
    function int(){const i=buf.readInt32LE(off);off+=4;return i}
    const count=int()
    assert(count>0)
    for(let j=0;j<count*6;j++) {
        assert(Number.isFinite(buf.readFloatLE(off)))
        off+=4
    }
    const groups=int()
    assert(groups>0)
    let triangles=0, dark=false
    for(let j=0;j<groups;j++){
        if(buf.readUIntBE(off,3)===0x112035)dark=true
        off+=3
        const n=int()
        assert(n>0&&n%3===0)
        for(let i=0;i<n;i++) {const index=int();assert(index>=0&&index<count)}
        triangles+=n/3
    }
    if(name==='Equipment')assert(dark)
    let poses=int()
    assert.strictEqual(poses,name.startsWith('Athlete')?226:0)
    assert.strictEqual(off+poses*count*12,buf.length)
    console.log(name,triangles,'triangles',groups,'materials',poses,'poses')
}
