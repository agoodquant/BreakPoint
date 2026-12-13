// Run the game logic with browser and GPU calls stubbed. No external dependencies.
const fs = require('fs')
const read = file => fs.readFileSync(file, 'utf8')
const source = ['roster','studio','graphics','stadium','athlete','camera','match','controls']
    .map(name => read('src/'+name+'.js')).join('\n')
const action = process.argv.includes('--export') ? 'tools/export.js' : 'tests/matches.js'
new Function('require', [read('tools/headless.js'),source,read(action)].join('\n'))(require)
