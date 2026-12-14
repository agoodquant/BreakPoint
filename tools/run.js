// Run the game logic with browser and GPU calls stubbed. No external dependencies.
const fs = require('fs')
const read = file => fs.readFileSync(file, 'utf8')
const source = ['roster','studio','graphics','stadium','athlete','camera','match','controls']
    .map(name => read('src/'+name+'.js')).join('\n')
const action = process.argv.includes('--export') ? 'tools/export.js' : 'tests/matches.js'
const task=process.argv.includes('--motion') ?
    read('tools/export.js').split('const uploadGpu')[0].replace('Unity/Assets/Resources/','dist/Court/')+'\n'+'const unityExport=false;\n'+read('tools/motions.js') :
    read(action)+(process.argv.includes('--export')?'\nconst unityExport=true;\n'+read('tools/motions.js'):'')
new Function('require', [read('tools/headless.js'),source,task].join('\n'))(require)

