function dialog(title,body,actions){
$('modal').hidden=false;$('panel').innerHTML='<small class=lime>BREAK POINT　 /　 ARCADE TENNIS</small><h2>'+title+'</h2>'+body
for(let [name,fn] of actions){let b=document.createElement('button');b.textContent=name;b.onclick=fn;if(name===actions[0][0])b.className='go';$('panel').append(b)}}
function home(){state='menu';$('hud').hidden=$('modal').hidden=true;$('menu').hidden=false;keys={}}
function finish(){
state='end';let next=mode===1&&!winner&&round<3
dialog(mode===1&&round===3&&!winner?'Cup champion!':players[winner].r.name+' wins', '<p>'+ (mode===2?games.join(' – '):points.join(' – '))+'　 •　 Longest rally　'+stats.best+' shots<br>Aces　'+stats.aces.join(' / ')+'　　 Winners　'+stats.winners.join(' / ')+'</p>'+(next?'<p>Next up　<strong>'+draw[round+1].name+'</strong></p>':''),[[next?'Next round':mode===1?'Restart cup':'Rematch',()=>{if(next)round++;start(!next)}],['Main menu',home]])}
const guide='<p><strong>Arrow keys</strong> move. Hold a shot key as the ball comes back to chase it automatically. While holding, steer left or right and aim deep with ↑ or short with ↓.</p><p><strong>Space</strong> serve / drive　 <strong>X</strong> slice　 <strong>C</strong> lob　 <strong>V</strong> drop<br>Release in the green zone for a fast serve. B changes cameras. R replays recent shots in slow motion. Run forward after hitting to intercept volleys.</p><p><strong>Local player 2</strong> uses WASD and F / G / H / J in the same shot order. Both players move in screen directions.</p>'
function pause(){if(movie){replay();return}
if(state==='paused'){state=oldState;$('modal').hidden=true;keys={};return}
if(['menu','end'].includes(state))return
oldState=state;state='paused';keys={};dialog('Time out',guide,[['Resume',pause],['Restart',()=>start()],['Main menu',home]])}
$('help').onclick=()=>dialog('How to play',guide+'<p>Quick 7 and local play are first to seven, win by two. The cup has four matches. Short sets are first to three games with a tiebreak at 2–2.</p>',[['Got it',home]])
$('start').onclick=()=>start();$('pause').onclick=pause
$('sound').onclick=()=>{$('sound').textContent=(muted=!muted)?'Audio off':'Audio on';audioStart()}
$('mode').onchange=()=>{$('level').disabled=pick('mode')===3;$('p1').previousElementSibling.textContent=['02　 Rival','02　 First rival','02　 Rival','02　 Player two'][pick('mode')]}
onkeydown=e=>{if(e.code==='KeyR'&&!e.repeat){replay();return}if(movie){if(e.code==='Escape')replay();return}if(e.code==='Escape'&&lab){studio(false);return}if(e.code==='KeyB'&&!e.repeat)camera();
if(e.code==='Escape'&&!e.repeat){if(state==='menu')home();else pause();return}
if(state==='menu'||state==='end'||state==='paused')return
if(bindings.flat().includes(e.code)){e.preventDefault();keys[e.code]=true}}
onkeyup=e=>keys[e.code]=false
onblur=()=>{if(movie)replay();keys={};if(!['menu','end','paused'].includes(state))pause()}
let last=0
function loop(ms){let dt=min(.05,(ms-last)/1000);last=ms
if(movie){screenReplay(ms*.001,dt);requestAnimationFrame(loop);return}
if(state==='menu')demoTime+=dt*(lab&&half?.5:1)
if(!['menu','paused','end'].includes(state))while(dt>0){let d=min(dt,1/120);play(d);pose();if(d>.00001)capture(d);dt-=d}
if(!['paused','end'].includes(state))frame(ms/1000)
requestAnimationFrame(loop)}
requestAnimationFrame(loop)
