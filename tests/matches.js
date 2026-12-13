studio(true); for(let i=0;i<2;i++)for(let j=0;j<3;j++){selectSide(i);preview(j);for(let q of [0,.7,1.5,1.68,1.96,2.6]){demoTime=q;frame(q)}} studio(false);frame(1);console.log(roster.length,arena.count,actors.count,extras.count)
for(let m=0;m<4;m++)for(let l=0;l<4;l++){
$('mode').selectedIndex=m;$('level').selectedIndex=l;$('court').selectedIndex=(m+l)%3;builds[0]=[l%3,m%3,l%2,m%2,(m+l)%3,l]; builds[1]=[m%3,l%3,1-l%2,1-m%2,m%3,(l+1)%4]; scene();start();let n=0;
while(state!=='end'&&n++<200000){keys={Space:true,ArrowLeft:rally%4===1,ArrowRight:rally%4===3,KeyF:true,KeyA:true};if(rally>22)keys={};play(1/120);pose();if(n<239)capture(1/120);if(n===240&&tape.length&&state!=='toss'){let test=JSON.stringify([state,points,ball]);replay();if(movie){screenReplay(2,1/60);movie.index=movie.hit;screenReplay(2,1/60);replay()}if(test!==JSON.stringify([state,points,ball]))throw Error('Replay changed state')};if(n%4000===0)frame(n/120)}
if(state!=="end")throw Error("Timeout");console.log('Mode',m,'level',l,'ticks',n,state,points,games,stats.best)
}
