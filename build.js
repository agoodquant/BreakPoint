// Run from the repository root with Node.js 20 or newer.
const fs = require('fs')
const path = require('path')
const {execFileSync} = require('child_process')
const read = name => fs.readFileSync('src/' + name,'utf8').replace(/^\uFEFF/,'')
const dir = path.resolve('dist')
fs.mkdirSync(dir,{recursive:true})
const modules = ['roster','studio','graphics','stadium','athlete','camera','match','controls']
const script = modules.map(name=>read(name+'.js')).join('\n')
new Function(script)
const game = read('layout.html').replace('/*STYLE*/',()=>read('style.css')).replace('/*GAME*/',()=>script)
const html = path.join(dir,'BreakPointChampionship.html')
fs.writeFileSync(html, game)
if(process.platform==='win32' && !process.argv.includes('--html-only')) {
    const exe=path.join(dir,'BreakPointChampionship.exe')
    const compiler=path.join(process.env.WINDIR,'Microsoft.NET','Framework64','v4.0.30319','csc.exe')
    execFileSync(compiler,['/nologo','/target:winexe','/out:'+exe,'/resource:'+html+',Game',path.resolve('windows','Launcher.cs')],{stdio:'inherit'})
}
console.log('Built',dir)
