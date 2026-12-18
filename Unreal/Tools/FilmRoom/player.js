"use strict";
const $=id=>document.getElementById(id);
const drawing={
 court:'<rect x="2" y="4" width="20" height="16" rx="2"/><path fill="currentColor" stroke="none" d="M10 8v8l6-4z"/>',
 fit:'<rect x="2.5" y="4" width="19" height="16" rx="2"/><path d="M3 8h18M3 16h18"/>',
 crop:'<path d="M6 2v14a2 2 0 0 0 2 2h14M2 6h14a2 2 0 0 1 2 2v14"/>',
 play:'<path fill="currentColor" stroke="none" d="M6.5 4a1.2 1.2 0 0 1 1.8-1l13 8a1.2 1.2 0 0 1 0 2l-13 8a1.2 1.2 0 0 1-1.8-1Z"/>',
 pause:'<path fill="currentColor" stroke="none" d="M5 4h5v16H5zm9 0h5v16h-5z"/>',
 back:'<path d="M4 5v14M20 5 8 12l12 7z"/>',
 next:'<path d="M20 5v14M4 5l12 7-12 7z"/>',
 loop:'<path d="M3 11V9a4 4 0 0 1 4-4h14m-3-3 3 3-3 3m3 5v2a4 4 0 0 1-4 4H3m3 3-3-3 3-3"/>',
 loud:'<path d="M3 9h4l5-4v14l-5-4H3Zm12-1a6 6 0 0 1 0 8m3-11a9 9 0 0 1 0 14"/>',
 mute:'<path d="M3 9h4l5-4v14l-5-4H3Zm13 1 5 5m-5 0 5-5"/>',
 full:'<path d="M4 9V4h5m6 0h5v5M4 15v5h5m6 0h5v-5"/>',
 exit:'<path d="M9 4v5H4m11-5v5h5M4 15h5v5m6 0v-5h5"/>',
 close:'<path d="M6 6l12 12M6 18 18 6"/>',
 keyboard:'<rect x="1.9" y="5.3" width="20.2" height="13.4" rx="2" stroke-width="1.5"/><path d="M6 9h.1m3.9 0h.1m3.9 0h.1m3.9 0h.1M6 12h.1m3.9 0h.1m3.9 0h.1m3.9 0h.1M8.6 15.2h6.8"/>'
};
function svg(key) {
  return '<svg aria-hidden="true" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">'+drawing[key]+'</svg>';
}
function setIcon(button,key,text) {
  button.innerHTML=svg(key);
  if(text) {button.title=text;button.setAttribute("aria-label",text)}
}
document.querySelectorAll("[data-icon]").forEach(b=>setIcon(b,b.dataset.icon));
const video=$("video"), player=$("player"), scrub=$("scrub");
const fps=60;
const formatTime=s=>Math.floor(s/60)+":"+String(Math.floor(s%60)).padStart(2,"0");
const pad=x=>String(x).padStart(2,"0");
let reel,clip,frame=0,loop=true,preview=true,token=0,phase=-1;
let af=0,callback=0,ticking=false,requestPlay=false;
let through=false,returnToPoint=null;
function throughMode(value) {
  through=value;
  $("loop").disabled=!!returnToPoint;
  $("through").setAttribute("aria-pressed",value);
  $("through").textContent=value?"Stop all":"Play all";
  $("through").title=(value?"Stop playback":"Play this collection continuously")+" (P)";
  $("loop").title=(value?"Loop collection":"Loop clip")+" (L)";
  $("loop").setAttribute("aria-label",value?"Loop collection":"Loop clip");
}
function playAll() {
  if(through){pause();throughMode(false);return}
  selectClip(0,{autoplay:true,sequence:true});
}
const clamp=x=>Math.max(0,Math.min(clip.count-1,Math.round(x)));
const where=t=>clamp(Math.floor(t*fps+.003)-clip.start);
function flash() {
  const el=$("flash");
  setIcon(el,video.paused?"pause":"play");
  el.classList.remove("pop");
  void el.offsetWidth;
  el.classList.add("pop");
}
function syncPlay() {
  const stopped=video.paused;
  const text=(stopped ? preview ? "Play from start" : "Play" : "Pause")+" (Space)";
  setIcon($("play"),stopped?"play":"pause",text);
  $("toggleSurface").setAttribute("aria-label",text);
}
let cells=[];
let shotTags=[],shownHit="";
function ballIndex(n) {
  if(!clip.balls.length)return -1;
  const later=clip.balls.findIndex(o=>o.when>n);
  return later===-1 ? clip.balls.length-1 : Math.max(0,later-1);
}
function showBall(index) {
  const i=ballIndex(index);
  if(i<0||!shotTags.length)return;
  const info=clip.balls[i],preview=index<info.when;
  const tag=i+"-"+preview;
  if(shownHit===tag)return;
  shownHit=tag;
  Array.from($("hits").children).forEach((btn,k)=>btn.setAttribute("aria-pressed",k===i&&!preview));
  if(clip.motion&&showMotion)return;
  if(clip.motion)$("whose").textContent=info.name+" · "+info.n;
  const number=preview?"Next hit":"Shot "+pad(info.n);
  shotTags[0].textContent=number;
  shotTags[1].textContent=info.name;
  const state=info.block?"Block":info.rise?"On the rise":(info.wing?"Stroke":"Serve");
  shotTags[2].textContent=state;
  shotTags[2].className=info.block?"block":info.rise?"rise":"";
  shotTags[3].textContent=info.kind;
  shotTags[4].textContent=info.speed+" km/h";
  shotTags[5].textContent=info.spin.toLocaleString("en-US")+" rpm";
  shotTags[6].textContent=(info.height/100).toFixed(2)+" m";
  shotTags[7].textContent=(info.net/100).toFixed(2)+" m";
  shotTags[8].textContent=info.wing?"Turn / goal":"Toss to hit";
  shotTags[9].textContent=info.wing?info.lead+" / "+info.target+" ms":info.lead+" ms";
}
function arrangeReadings() {
  const inside=!!document.fullscreenElement&&matchMedia("(min-width:1100px) and (min-height:740px)").matches;
  const anchor=inside?$("coach"):$("selection");
  const box=$("measures");
  if(box.parentElement!==anchor)anchor.append(box);
  $("selection").classList.toggle("withReadings",!box.hidden&&!inside);
  $("coach").classList.toggle("withStats",!box.hidden&&inside);
}
let showMotion=true;
const motionRows=[
  ["Racket speed","Speed of the centre of the strings over the court"],
  ["Path angle","Angle of racket travel above or below horizontal"],
  ["Shoulder / hip","Difference in rotation between the chest and pelvis"],
  ["Run speed","Player speed along the court, excluding vertical movement"],
  ["Hip height","Midpoint of both hip joints above the surface"],
  ["Foot lead","Which ankle is closer to the net and by how much"]
];

function selectReadings(body) {
  if(!clip.motion||showMotion===body)return;
  showMotion=body;
  initReadings();
  updateReadings(frame);
}

function showPlayer(index) {
  const data=clip.motion;
  const kmh=data.racket_kmh[index],angle=data.path_deg[index];
  const lead=data.right_lead_cm[index];
  const values=[
    kmh+" km/h",
    kmh===0?"—":(angle>0?"+":"")+angle+"°",
    data.separation_deg[index]+"°",
    (data.run_dm_s[index]/10).toFixed(1)+" m/s",
    data.hips_cm[index]+" cm",
    Math.abs(lead)<2?"Level":(lead>0?"Right ":"Left ")+Math.abs(lead)+" cm"
  ];
  values.forEach((text,i)=>{if(cells[i].textContent!==text)cells[i].textContent=text});
}

function initReadings(){
  cells=[];shotTags=[];shownHit="";
  const body=!!clip.motion&&showMotion;
  $("readingMode").hidden=!clip.motion;
  $("impactHead").hidden=!!clip.motion;
  $("showPlayer").setAttribute("aria-pressed",body);
  $("showBall").setAttribute("aria-pressed",!body);
  $("measures").classList.toggle("moving",body);
  if(clip.motion)$("whose").textContent=clip.player;
  $("hits").replaceChildren();
  $("hits").hidden=clip.balls.length<=1;
  $("measures").hidden=!clip.stats&&!clip.balls.length;
  $("measures").classList.toggle("inMatch",!!clip.balls.length);
  $("selection").classList.toggle("withShots",clip.balls.length>1);
  arrangeReadings();
  const field=(name,scope,detail,tag="th")=>{
    const el=document.createElement(tag);
    el.textContent=name;
    if(detail)el.title=detail;
    if(scope)el.setAttribute("scope",scope);
    return el;
  };
  if(!clip.stats){
    if(!clip.balls.length)return;
    const num=field("","col"),who=field("","col");
    $("measureNames").replaceChildren(num,who);
    shotTags=[num,who];
    const list=[
      ["Stroke","Type of stroke at contact"],["Ball speed","Speed leaving the strings"],
      ["Spin","Rotation rate of the ball at contact"],["Height","Ball height above the court at contact"],
      ["From net","Depth of the contact point from the net"],
      ["Turn / goal","Time from starting the turn to impact compared with this player's target. For a serve, the time since starting the toss."]
    ];
    if(body) {
      $("measureBody").replaceChildren(...motionRows.map(([name,detail])=>{
        const row=document.createElement("tr");
        const val=field("","",detail,"td");
        cells.push(val);
        row.append(field(name,"row",detail),val);
        return row;
      }));
    } else {
      $("measureBody").replaceChildren(...list.map(([name,desc])=>{
        const label=field(name,"row",desc),value=field("","",desc,"td");
        const row=document.createElement("tr");
        if(name==="Stroke"||name==="Turn / goal")shotTags.push(label,value);
        else shotTags.push(value);
        row.append(label,value);
        return row;
      }));
    }
    $("hits").replaceChildren(...clip.balls.map(b=>{
      const btn=document.createElement("button");
      btn.title="Shot "+b.n+" · "+b.name+" · "+b.kind.toLowerCase();
      btn.setAttribute("aria-label",btn.title);
      btn.textContent=b.n;
      btn.onclick=()=>jump(b.when);
      return btn;
    }));
    return;
  }
  $("measureNames").replaceChildren(field("Swing","col"),...clip.stats.map(c=>field(c.label,"col")));
  const labels=[
    ["Racket","String centre speed in this frame","km/h"],
    ["Path angle","Up or down relative to a level swing",""],
    ["Shoulder / hip","How far the shoulders have turned relative to the hips",""],
    ["Ball speed","Ball speed as it leaves the racket","km/h"],
    ["Spin","Rotation rate of the ball as it leaves the racket","rpm"]
  ];
  $("measureBody").replaceChildren(...labels.map(([label,detail,unit],i)=>{
    const row=document.createElement("tr");
    row.append(field(label,"row",detail));
    cells[i]=clip.stats.map(track=>{
      const t=field("","",detail,"td");
      const span=field("","","","span");
      t.append(span);
      if(unit)t.append(field(unit,"","","small"));
      if(i===3)span.textContent=track.ball;
      if(i===4)span.textContent=track.spin.toLocaleString("en-US");
      row.append(t);
      return span;
    });
    return row;
  }));
}
function updateReadings(index) {
  if(!clip.stats){
    showBall(index);
    if(clip.motion&&showMotion)showPlayer(index);
    return;
  }
  if(!cells.length)return;
  clip.stats.forEach((track,side)=>{
    const [kmh,angle,turn]=track.values[index];
    cells[0][side].textContent=kmh;
    cells[1][side].textContent=angle<-90?"—":(angle>0?"+":"")+angle+"°";
    cells[2][side].textContent=turn+"°";
  });
}

function render(now) {
  frame=clamp(now);
  updateReadings(frame);markAngle();
  scrub.value=frame;
  $("rail").style.setProperty("--progress",100*frame/(clip.count-1)+"%");
  $("elapsed").textContent=formatTime(frame/fps);
  $("back").disabled=frame===0;
  $("next").disabled=frame===clip.count-1;
  const hold=Math.min(clip.freeze,Math.max(0,frame-clip.impact));
  const dif=frame-clip.impact-hold;
  const atContact=clip.hits.includes(frame) || !!clip.freeze && dif===0;
  const ms=Math.round(Math.abs(dif)*1000/fps/clip.slow);
  const soon=clip.segment==="stroke";
  const moment=clip.segment==="line"?"Line review":atContact?"Contact":soon?(dif<0?"Before contact":"Follow-through"):(frame<clip.hits[0]?"Opening":"Match play");
  $("moment").textContent=moment;
  $("clock").textContent=soon?(dif===0?"0":(dif<0?"−":"+")+ms)+" ms":formatTime(frame/fps)+"."+pad(Math.floor(frame%60*100/60));
  const reading=moment+"   "+$("clock").textContent;
  $("fsStamp").textContent=reading;
  $("frameCount").textContent="Frame "+String(frame+1).padStart(3,"0")+" / "+clip.count;
  scrub.setAttribute("aria-valuetext",reading+", frame "+(frame+1)+" of "+clip.count);
  const f=frame-hold;
  const near=clip.frames.map(x=>Math.abs(x-(x>clip.impact?clip.freeze:0)-f));
  const idx=clip.segment==="rally"?Math.max(0,clip.frames.filter(x=>x<=frame).length-1):near.indexOf(Math.min(...near));
  if(phase!==idx) {
    phase=idx;
    Array.from($("cues").children).forEach((b,i)=>b.setAttribute("aria-pressed",i===phase));
    $("note").textContent=clip.notes[phase];
  }
}
function stopClock() {
  ticking=false;
  if(af)cancelAnimationFrame(af);
  if(callback&&video.cancelVideoFrameCallback)video.cancelVideoFrameCallback(callback);
  af=callback=0;
}
function pause() {
  requestPlay=false;
  stopClock();
  video.pause();syncPlay();
}
// Seek a quarter of a frame inside the sample to avoid rounding to the
// preceding picture on lower-precision browser clocks.
function seek(n) {
  n=clamp(n);
  video.currentTime=(clip.start+n+.25)/fps;
  render(n);
}
function jump(n) {
  if(video.readyState<1)return;
  preview=false;
  pause();seek(n);
}
function step(delta) {
  // The comparison movie deliberately holds the contact pose. A manual
  // step traverses distinct pictures even from the middle of that hold.
  const p=clip.impact, skip=clip.freeze;
  const current=frame-Math.min(skip,Math.max(0,frame-p));
  const target=current+delta;
  jump(target+(target>p?skip:0));
}
function nextHit() {
  jump(clip.hits.find(n=>n>frame)??clip.hits[0]??clip.frames[clip.primary]);
}
function advance(t) {
  if(!ticking||video.seeking||video.paused)return;
  const absolute=Math.floor(t*fps+.003);
  if(through){
    // Let the decoder cross the cut in the joined movie. Reopening it
    // or seeking to the next chapter would lose frames and interrupt sound.
    if(absolute>=clip.start+clip.count||absolute<clip.start){
      const index=films[reel].clips.findIndex(c=>absolute>=c.start&&absolute<c.start+c.count);
      if(index<0)return;
      describe(index,true,false);
    }
    render(absolute-clip.start);
    return;
  }
  if(absolute>=clip.start+clip.count-1){
    if(returnToPoint){resumePoint();return}
    if(loop) {seek(0); if(video.ended)start()}
    else jump(clip.count-1);
  }else if(absolute>=clip.start)render(absolute-clip.start);
}
function animate() {
  stopClock();ticking=true;
  if(video.requestVideoFrameCallback) {
    const onFrame=(time,metadata)=>{
      advance(metadata.mediaTime);
      if(ticking)callback=video.requestVideoFrameCallback(onFrame);
    };
    callback=video.requestVideoFrameCallback(onFrame);
  }else{
    const tick=()=>{advance(video.currentTime);if(ticking)af=requestAnimationFrame(tick)};
    af=requestAnimationFrame(tick);
  }
}
function start() {
  if(video.readyState<1) {requestPlay=true;return}
  const tag=token;
  if(preview||(!through&&frame>=clip.count-1))seek(0);
  preview=false;
  requestPlay=true;
  video.playbackRate=Number($("speed").value);
  video.play().catch(()=>{
    if(token===tag){requestPlay=false;syncPlay()}
  });
}
function toggle(){if(video.paused)start();else pause()}
video.addEventListener("play",()=>{syncPlay();animate();revealControls()});
video.addEventListener("pause",()=>{stopClock();syncPlay();revealControls()});
video.addEventListener("ended",()=>{
  if(returnToPoint){resumePoint();return}
  if(through){
    if(loop)selectClip(0,{autoplay:true,sequence:true});
    else {throughMode(false);jump(clip.count-1)}
  }else if(loop){seek(0);start()}else jump(clip.count-1);
});
video.addEventListener("loadeddata",()=>{if(!video.seeking)$("loading").hidden=true});
video.addEventListener("error",()=>{
  $("loading").hidden=true;
  $("error").hidden=false;
  pause();
});
video.addEventListener("seeked",()=>{
  $("loading").hidden=true;
  if(video.paused && video.readyState>=1 && !video.seeking)render(where(video.currentTime));
});
let preferFull=null;
function frameImage() {
  const available=clip.trim;
  const button=$("fit");
  button.hidden=!available;
  const full=preferFull??(clip.id<24);
  player.classList.toggle("trim",available&&!full);
  setIcon(button,full?"crop":"fit",full?"Crop to the action (C)":"Show full recording (C)");
}
function toggleFit(){
  if(!clip.trim)return;
  preferFull=player.classList.contains("trim");frameImage();
}
function relatedShot() {
  if(!clip.angles?.length) return null;
  return clip.angles.reduce((a,b)=>Math.abs(a.at-frame)<=Math.abs(b.at-frame)?a:b);
}
function otherView(link) {
  if(!link)return;
  selectGroup(link.tab,link.index,{bookmark:link.frame});
}
function resumePoint() {
  if(!returnToPoint)return;
  const {index,bookmark,autoplay,sequence}=returnToPoint;
  selectGroup(0,index,{bookmark,autoplay,sequence});
}
function replayShot() {
  if(returnToPoint){resumePoint();return}
  const link=relatedShot();
  if(!link||reel!==0||video.readyState<1)return;
  // The rally can be paused, running through a collection, or waiting
  // on the cover frame. Restore that exact state after one slow replay.
  const origin={index:films[reel].clips.indexOf(clip),bookmark:preview?null:frame,
                autoplay:!video.paused,sequence:through};
  selectGroup(link.tab,link.index,{autoplay:true,origin,scroll:true});
}
function matchAngles() {
  const row=$("angles");
  row.hidden=!clip.angles?.length;
  row.replaceChildren();
  row.dataset.shot="";
  if(row.hidden)return;
  const label=document.createElement("span");
  label.textContent=clip.segment==="rally"?"Slow motion":"Full point";
  row.append(label);
  for(const link of clip.angles) {
    const b=document.createElement("button");
    b.title=label.textContent+" at shot "+link.number+" · "+link.description;
    b.setAttribute("aria-label",b.title);
    b.textContent="Shot "+link.number;
    b.onclick=()=>otherView(link);
    row.append(b);
  }
  const mark=document.createElement("kbd");
  mark.textContent="Z";
  mark.title="Switch views at the closest linked shot";
  row.append(mark);
  if(reel===0||returnToPoint){
    const replay=document.createElement("button");
    replay.className="replay";
    replay.textContent=returnToPoint?"Back to point":"Play replay";
    replay.title=returnToPoint?"Return to the original point (R)":"Play the closest linked stroke, then return here (R)";
    replay.setAttribute("aria-keyshortcuts","R");
    replay.onclick=replayShot;
    const key=document.createElement("kbd");
    key.textContent="R";
    row.append(replay,key);
  }
}
function markAngle() {
  const link=relatedShot();
  if(!link || $("angles").dataset.shot===String(link.number))return;
  $("angles").dataset.shot=String(link.number);
  [...$("angles").querySelectorAll("button")].forEach((b,i)=>{
    if(i>=clip.angles.length)return;
    b.classList.toggle("nearest",link===clip.angles[i]);
    if(link===clip.angles[i]) b.setAttribute("aria-keyshortcuts","Z");
    else b.removeAttribute("aria-keyshortcuts");
  });
}
function label(tag,name,style) {
  const el=document.createElement(tag);
  if(name!==undefined) el.textContent=name;
  if(style) el.className=style;
  return el;
}
function describe(index,scroll,cover) {
  const group=films[reel];
  index=(index+group.clips.length)%group.clips.length;
  clip=group.clips[index];
  preview=cover;phase=-1;
  syncPlay();
  $("title").textContent=clip.name;
  $("title").title=clip.intro||clip.name;
  const athlete=$("athlete");
  athlete.replaceChildren(label("b",clip.player),label("span","/"),document.createTextNode(clip.guide));
  if(films[reel].archive)athlete.append(label("span","/"),document.createTextNode("Archive"));
  $("counter").textContent=pad(index+1)+" / "+pad(group.clips.length);
  $("duration").textContent=formatTime(clip.count/fps);
  $("legend").hidden=!clip.trim;
  frameImage();
  $("marks").replaceChildren();
  for(const hit of clip.hits) {
    const node=document.createElement("i");
    node.style.left=100*hit/(clip.count-1)+"%";
    $("marks").append(node);
  }
  $("cues").replaceChildren(...clip.phases.map((caption,i)=>{
    const button=document.createElement("button");
    button.textContent=caption;
    button.title="Jump to "+caption.toLowerCase()+" ("+(i+1)+")";
    button.onclick=()=>jump(clip.frames[i]);
    return button;
  }));
  initReadings();matchAngles();
  const list=$("clips");
  Array.from(list.children).forEach((b,n)=>b.setAttribute("aria-current",n===index));
  if(scroll&&list.scrollHeight>list.clientHeight){
    const active=list.children[index].getBoundingClientRect(),box=list.getBoundingClientRect();
    if(active.top<box.top)list.scrollTop+=active.top-box.top-2;
    else if(active.bottom>box.bottom)list.scrollTop+=active.bottom-box.bottom+2;
  }
  if(scroll&&matchMedia("(max-width:950px)").matches&&player.getBoundingClientRect().top<0){
    document.querySelector(".title").scrollIntoView({block:"start"});
  }
  scrub.max=clip.count-1;
  $("error").hidden=true;
}
function selectClip(index,{autoplay=false,scroll=true,bookmark=null,sequence=false,origin=null}={}) {
  pause();
  returnToPoint=origin;
  throughMode(sequence);
  const tag=++token;
  const group=films[reel];
  describe(index,scroll,bookmark===null);
  const previewAt=bookmark??clip.cover??(clip.segment==="rally"?clip.hits[0]:clip.frames[clip.primary]);
  render(previewAt);
  requestPlay=autoplay;
  const ready=()=>{
    if(token!==tag)return;
    if(requestPlay){
      if(!preview)seek(previewAt);
      start();
    }else seek(previewAt);
    if(!video.seeking) $("loading").hidden=true;
  };
  if(video.getAttribute("src")!==group.file||video.error) {
    $("loading").hidden=false;
    video.onloadedmetadata=ready;
    video.src=group.file;
    video.load();
  }else if(video.readyState>=1) ready();
  else video.onloadedmetadata=ready;
}
function selectGroup(i,index=0,options={}){
  if(reel===i)return;
  reel=i;
  const group=films[i];
  $("group").textContent=group.label;
  Array.from($("reels").children).forEach((b,k)=>b.setAttribute("aria-pressed",i===k));
  $("clips").replaceChildren(...group.clips.map((take,j)=>{
    const b=document.createElement("button");
    b.className="shot";
    const image=document.createElement("img");
    image.src=take.poster;
    image.alt="";
    const preview=label("span",undefined,"preview");
    preview.append(image,label("span",formatTime(take.count/fps),"length"));
    const info=label("span");
    info.append(label("span",take.name,"name"),label("span",take.player,"by"));
    b.append(preview,info);
    b.onclick=()=>selectClip(j,{autoplay:!video.paused});
    return b;
  }));
  $("clips").scrollTop=0;
  selectClip(index,{scroll:options.bookmark!=null,...options});
  const strip=$("reels"), active=strip.children[i];
  if(strip.scrollWidth>strip.clientWidth) {
    const b=active.getBoundingClientRect(), outer=strip.getBoundingClientRect();
    if(b.left<outer.left||b.right>outer.right)strip.scrollLeft+=b.left-outer.left-12;
  }
}
$("reels").replaceChildren(...films.map((group,i)=>{
  const b=document.createElement("button");
  b.textContent=group.name;b.onclick=()=>selectGroup(i);return b;
}));
function mute() {
  video.muted=!video.muted;
  setIcon($("vol"),video.muted?"mute":"loud",video.muted?"Unmute (M)":"Mute (M)");
}
function toggleLoop(){
  if(returnToPoint)return;
  loop=!loop;
  $("loop").setAttribute("aria-pressed",loop);
}
async function fullscreen(){
  try{
    if(document.fullscreenElement)await document.exitFullscreen();
    else if(player.requestFullscreen)await player.requestFullscreen();
    else if(video.webkitEnterFullscreen)video.webkitEnterFullscreen();
  }catch{ /* Fullscreen may be disabled by an embedded viewer. */ }
}
// Court-only playback uses the same video element and media clock.
let fadeTimer=0;
function revealControls(){
  if(fadeTimer)clearTimeout(fadeTimer);
  fadeTimer=0;
  player.classList.remove("idle");
  if(!player.classList.contains("courtOnly")||video.paused)return;
  fadeTimer=setTimeout(()=>player.classList.add("idle"),1850);
}
async function courtOnly(){
  const clean=!player.classList.contains("courtOnly");
  player.classList.toggle("courtOnly",clean);
  if(clean&&!document.fullscreenElement){
    await fullscreen();
    if(!document.fullscreenElement)player.classList.remove("courtOnly");
  }
  revealControls();
}
player.addEventListener("pointermove",revealControls);
player.addEventListener("focusin",revealControls);
window.addEventListener("resize",()=>{if(clip)arrangeReadings()});
document.addEventListener("fullscreenchange",()=>{
  arrangeReadings();
  const full=!!document.fullscreenElement;
  if(!full)player.classList.remove("courtOnly");
  revealControls();
  setIcon($("full"),full?"exit":"full",full?"Exit fullscreen (F)":"Fullscreen (F)");
});
$("toggleSurface").onclick=()=>{toggle();flash()};
$("play").onclick=toggle;
$("back").onclick=()=>step(-1);
$("next").onclick=()=>step(1);
$("vol").onclick=mute;
$("loop").onclick=toggleLoop;
$("through").onclick=playAll;
$("showPlayer").onclick=()=>selectReadings(true);
$("showBall").onclick=()=>selectReadings(false);
$("courtOnly").onclick=courtOnly;
$("showControls").onclick=courtOnly;
$("full").onclick=fullscreen;
$("fit").onclick=toggleFit;
$("speed").onchange=e=>{video.playbackRate=Number(e.target.value);e.target.blur()};
$("help").onclick=()=>{pause();$("keys").showModal()};
$("close").onclick=()=>$("keys").close();
$("keys").onclick=e=>{
  const box=$("keys").getBoundingClientRect();
  if(e.clientX<box.left||e.clientX>box.right||e.clientY<box.top||e.clientY>box.bottom)$("keys").close();
};
scrub.oninput=()=>jump(Number(scrub.value));
window.addEventListener("keydown",e=>{
  if(e.altKey||e.metaKey||e.ctrlKey||$("keys").open||e.target.tagName==="SELECT")return;
  const k=e.key.toLowerCase();
  if(e.repeat&&!k.startsWith("arrow")){
    if(k===" "||k==="["||k==="]")e.preventDefault();
    return;
  }
  if(k===" ")toggle();
  else if(k==="arrowleft"||k==="arrowright")step((k==="arrowleft"?-1:1)*(e.shiftKey?6:1));
  else if(k==="home")jump(0);
  else if(k==="end")jump(clip.count-1);
  else if(k==="n")nextHit();
  else if(k==="t"&&clip.motion)selectReadings(!showMotion);
  else if(k==="z" && clip.angles?.length)otherView(relatedShot());
  else if(k==="r" && (reel===0||returnToPoint))replayShot();
  else if(k==="p")playAll();
  else if(k==="l")toggleLoop();
  else if(k==="f")fullscreen();
  else if(k==="h")courtOnly();
  else if(k==="c" && clip.trim)toggleFit();
  else if(k==="m")mute();
  else if(k==="?"&&!document.fullscreenElement)$("help").click();
  else if(k==="["||k==="]")selectClip(films[reel].clips.indexOf(clip)+(k==="]"?1:-1),{autoplay:!video.paused});
  else if(/^[1-5]$/.test(k)&&Number(k)<=clip.frames.length)jump(clip.frames[Number(k)-1]);
  else return;
  e.preventDefault();
});
selectGroup(0);

document.querySelectorAll(".films a").forEach(link=>link.addEventListener("click",pause));
