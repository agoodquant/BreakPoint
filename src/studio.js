const techniques=[
['Service motion','Compact snap','High toss','Kick serve'],
['Forehand','Power drive','Topspin loop','Inside-out whip'],
['Backhand','One-handed','Two-handed'],
['Dominant hand','Right','Left'],
['Footwork','Split step','Deep slide','Quick recovery'],
['Athlete & kit','Nico  /  Deep ocean','Malik  /  Paprika','Ari  /  Glacier','Leo  /  Alpine']]
const standard=[[1,0,1,0,0,0],[2,1,0,0,1,1]],builds=standard.map(a=>a.slice())
let lab=false,edit=0,demo=1,demoTime=0,viewMode=0,half=false,activeDemo=0
const ease=x=>(x=clamp(x,0,1),x*x*(3-2*x)),lerp=(x,y,s)=>x+(y-x)*s
function strokeLabel(a,d){return techniques[d][a[d]+1]+(d===1?' forehand':d===2?' backhand':'')}
function preview(j){
 demo=j;demoTime=0
 let a=builds[edit]
 $('shotLabel').textContent=strokeLabel(a,j)
 $('trait').textContent=[
 ['A short wind-up with a quick release and extra speed.','A longer loading phase gives you more time to aim.','More net clearance and a high, kicking bounce.'],
 ['A direct swing sends a faster ball through the court.','A low-to-high swing produces a higher arc and bounce.','Extra lateral curve opens up angles to the outside.'],
 ['An extended arm adds reach on wide returns.','Both hands stay on the grip for a compact, controlled return.']][j][a[j]]
}
function selectSide(j){
 edit=j;$('one').className=j?'':'chosen';$('two').className=j?'chosen':''
 $('editor').innerHTML=techniques.map(([name,...opts],k)=>'<label for=spec'+k+'>'+name+'</label><select id=spec'+k+'>'+opts.map(v=>'<option>'+v+'</option>').join('')+'</select>').join('')
 techniques.forEach((a,k)=>{let e=$('spec'+k);e.selectedIndex=builds[edit][k];e.onchange=()=>{builds[edit][k]=e.selectedIndex;preview(k<3?k:demo)};e.onfocus=()=>{if(k<3&&k!==demo)preview(k)}})
 preview(demo)
}
function studio(open){
 lab=open;demoTime=0
 $('setup').hidden=$('venue').hidden=open
 $('workshop').hidden=$('labtools').hidden=$('demoTag').hidden=!open
 if(open)selectSide(0)
}
$('studio').onclick=()=>studio(true);$('done').onclick=()=>studio(false)
$('one').onclick=()=>selectSide(0);$('two').onclick=()=>selectSide(1)
$('restore').onclick=()=>{builds[edit]=standard[edit].slice();selectSide(edit)}
$('repeat').onclick=()=>preview((demo+1)%3)
$('motion').onclick=()=>{$('motion').textContent=(half=!half)?'1× Speed':'½ Speed'}
$('angle').onclick=()=>viewMode=(viewMode+1)%3
const gear=[
 [0xb87350,0x251813,0x0a4663,0x57f6cc,0xe1e9ed],
 [0x804330,0x191318,0xe4432b,0xffc677,0x162139],
 [0xd59876,0x4d3022,0xe5edf0,0x177cfa,0x15294a],
 [0xbd7851,0x2c201d,0x266e4e,0xe2fc63,0x101f2c]
]
const serveTime=p=>[.385,.715,.565][p.spec[0]]
const sideOf=(p,i)=>p.side*(i?-1:1)*(p.spec[3]?-1:1)
