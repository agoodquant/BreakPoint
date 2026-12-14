// Generate native motion banks into the build directory. See tools/export.js for the shared layout.
fsys.mkdirSync('dist/Court',{recursive:true})
for (let j=0;j<(unityExport?2:4);j++) {
    const p=make(0), markers=[]
    if(unityExport&&j===0)p.rig=[]
    p.spec=[0,0,0,0,0,j]
    p.z=0
    function geometry(){
        V.length=I.length=0
        athlete(p,0,0,false)
        if(p.rig)markers.push(...p.rig.flatMap(([x,y,z],i)=>[x,y,i===17?z:-z]))
        if(!V.every(Number.isFinite)) throw Error('Invalid mesh')
        return V.slice()
    }
    const rest=geometry(), indices=I.slice(), poses=[]
    function clip(type,style,slice=false,over=false){
        p.motion=type
        p.spec[type]=style
        p.slice=slice;p.over=over
        p.contact=type===0?2.64:over?2.29:1.05
        p.meet=type===0?[.17,2.64,-.255]:over?[.22,2.29,-.46]:[type===1?.8:-.8,1.05,-.46]
        for(let frame=0;frame<=16;frame++){
            p.anim=frame/8-1
            poses.push(geometry())
        }
    }
    for(let motion=0;motion<3;motion++) {
        const choices=motion===2?2:3
        for(let style=0;style<choices;style++)clip(motion,style)
    }
    clip(1,0,true);clip(2,0,true);clip(1,0,false,true)
    p.over=false;p.slice=false;p.anim=-2;p.run=1;p.dx=5
    for(let stride=0;stride<3;stride++){
        p.spec[4]=stride
        for(let k=0;k<=12;k++){p.step=k*PI/6;poses.push(geometry())}
    }
    if(poses.length!==226) throw Error('Unexpected sample count')
    if(p.rig){
        if(markers.length!==227*54||!markers.every(Number.isFinite))throw Error('Invalid joint clip')
        save('JointClips.bytes',Buffer.from(Float32Array.from(markers).buffer))
    }
    bake((unityExport?'Athlete':'Motion')+j,rest,indices,poses)
}
// The different city markings, kit bags and flowers are authored in the stadium generator.
if(unityExport)return;
const push=upload
upload=(model,isDynamic)=>{
    if(model===furniture)bake('Venue'+surf,V,I)
    push(model,isDynamic)
}
for(let n=0;n<3;n++){
    V.length=I.length=0
    $('court').selectedIndex=n
    scene()
}
