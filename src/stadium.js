const white=0xfafcff,dark=0x112035,lime=0xd7ff35,red=0xff513d
const glyph={
A:'062046 1333',B:'060030414233034344453606',C:'400011051646',D:'06003041453606',E:'40000646 0333',F:'400006 0333',G:'401001051636454323',H:'0006 4046 0343',I:'0040 2026 0646',J:'4045361605',K:'0006 400346',L:'000646',M:'0600234046',N:'06004640',O:'103041453616050110',P:'06003041423303',Q:'103041453616050110 2446',R:'06003041423303 2346',S:'40100102133344453606',T:'0040 2026',U:'000516364540',V:'002640',W:'0006234640',X:'0046 4006',Y:'002340 2326',Z:'00400646'}
function word(str,center,dx,dy,h,col,weight=.064){
 let scale=h/6,offset=(str.length*6-2)/2
 for(let j=0;j<str.length;j++){
 for(let line of (glyph[str[j]]||'').split(' ')){
 let last
 for(let k=0;k<line.length;k+=2){
 let pt=add(center,add(mul(dx,(Number(line[k])+6*j-offset)*scale),mul(dy,(3-Number(line[k+1]))*scale)))
 if(last)rod(last,pt,h*weight,col,3,5)
 last=pt}}}}
function lightTower(x,z){
 for(let i of [-1,1])rod([x+i*.22,5,z],[x+i*.22,13.46,z],.092,dark)
 block(x,13.37,z,3.31,1.36,.26,dark)
 for(let j=-4;j<=4;j++)for(let i=0;i<3;i++)block(x+j*.354,12.979+i*.394,z+.144,.305,.31,.046,0xfaffff,3)}
function courtside(x,z,side){
 let skin=0xc78463,navy=0x172b4a,tee=0x427887
 for(let k of [-1,1]){
 let hip=[x+k*.11,.87,z],knee=[x+k*.203,.456,z+.17],foot=[x+k*.278,.085,z]
 rod(hip,knee,.084,navy);rod(knee,foot,.056,skin);rod(mix(knee,foot,.54),foot,.063,white)
 oval(foot,.078,.076,.156,white)
 let shoulder=[x+k*.2,1.277,z+.19],elbow=[x+k*.222,.947,z+.27]
 rod(shoulder,elbow,.052,skin);rod(elbow,[k*.182+x,.643,z+.18],.04,skin)
 rod(shoulder,mix(shoulder,elbow,.46),.074,tee)}
 loft([x,.784,z],[x,1.38,z+.21],[[0,.211,.126],[.33,.19,.136],[.82,.248,.135],[1,.09,.08]],tee)
 oval([x,1.455,z+.29],.104,.14,.118,skin,5)
 oval([x,1.54,z+.29],.115,.072,.128,navy)
 oval([x,1.51,z+.391],.11,.012,.09,navy)}
function planter(x,z){
 block(x,.205,z,.9,.41,2.44,0x203749)
 for(let j=0;j<39;j++){
 let p=[x+rand()*.78-.39,.4+rand()*.26,z+rand()*2.28-1.14]
 oval(p,.18,.25,.196,[0x376c37,0x385c33,0x235039,0x678546][j%4],0,6)
 if(j%2)oval(add(p,[0,.214,0]),.082,.075,.08,surf===0?0xffb796:0xf0e8fc,0,6)}}
function cabana(x,z){
 let p=[x,2.27,z]
 rod([x,0,z],p,.026,white)
 for(let j=0;j<16;j++){
 let r=j*PI/8,v=r+PI/8
 let a=[x+1.19*cos(r),1.96,z+1.19*sin(r)],b=[x+1.19*cos(v),1.96,z+1.19*sin(v)]
 face(p,b,a,p,j%2?0xe9eded:0xd3dfeb);face(a,b,add(b,[0,-.115,0]),add(a,[0,-.115,0]),j%2?0xeceef3:0xcddbe6)
 rod(a,p,.012,0x969daa)}}
function scene(){
surf=pick('court');seed=43;num('night',pick('lights'))
$('locationName').textContent=['Miami Open Air','Paris Sunset','London Green'][surf]
$('caption').textContent=['HARD　 /　 BALANCED BOUNCE','CLAY　 /　 HIGH BOUNCE','GRASS　 /　 LOW BOUNCE'][surf]
num('surface',surf);vec('sun',[[.58,1,-.59],[-.89,.88,-.52],[.31,1,-.54]][surf]);vec('sky',rgb([0x3694de,0x7962b3,0x5bafda][surf]))
vec('base',rgb([0x235798,0xbb5935,0x448759][surf]));vec('outer',rgb([0x2f777c,0xd26a43,0x3c7144][surf]))
const board=[0x0a2541,0x123129,0x122d29][surf],accent=[0x69f6ea,0xffc982,0xd4efac][surf]
block(0,8,0,82,55,88,white,4)
face([-13,0,21],[13,0,21],[13,0,-21],[-13,0,-21],white,1)
for(let j=0;j<29;j++){
let x=j*2.2-31,h=5+rand()*13,z=-32-rand()*5
block(x,h/2,z,2,h,2,0x6b829d,10)
if(j%3===0)block(x,h+1,z,.1,2,.1,0xbec7da)
for(let k=1;k<h;k+=.83)block(x,k,z+1.01,1.9,.26,.03,0xbfd6e3)}
for(let end of [true,false])for(let sign of [-1,1]){
if(end&&sign===1)continue
let span=end?12:19,depth=end?19:12
function xyz(x,y,z){return end?[x,y,(depth+z)*sign]:[(depth+z)*sign,y,x]}
function cube(x,y,z,w,h,d,color,m=0){block(...xyz(x,y,z),end?w:d,h,end?d:w,color,m)}
cube(0,1,0,span*2,2,.3,board)
cube(0,1.95,-.16,span*2,.05,.04,accent,3)
cube(0,.13,-.16,span*2,.11,.04,dark)
for(let i=-2;i<=2;i++){
 let x=i*span*.391
 let normalDir=end?[1,0,0]:[0,0,sign]
 let brand=['PULSE','APEX','BREAK POINT','FORMA','PULSE'][i+2]
 let center=xyz(x,1,-.198)
 if(i===0&&end)word(brand,center,normalDir,up,.336,white,.061)
 else{
 word(brand,center,normalDir,up,.39,i%2?0xf2f8ff:accent,.059)
 for(let k=0;k<3;k++){
 let r=x-(end?1:sign)*(1.61+k*.16)
 rod(xyz(r-.1,.81,-.193),xyz(r+.1,1.19,-.193),.043,k?white:accent,3)}}
}
for(let j=-1;j<=1;j++){
 let x=j*span*.64
 cube(x,1.8,-.23,.11,.085,.2,dark)
 cube(x,1.81,-.34,.08,.06,.02,0x597184)}
for(let row=0;row<11;row++){
let h=2+row*.49,z=.51+row*.795,w=span+row*.794
cube(0,h-.28,z,2*w,.574,.83,0x344158,11)
for(let x=-w+.33;x<w;x+=.595){
if(abs(x)%5.92<.66)continue
cube(x,h+.325,z+.086,.456,.57,.122,0x1f3752,11)
if(rand()<.076)continue
let col=[0xf3eee6,0xece7de,0xabc4cb,0x497b97,0xd17157,0x1d293d,0xc5b995,0xe6dad5,0x365c57,0xbabec6,0x54263c,0x938275,0x8baccd,0x929dba][Math.floor(rand()*14)],k=rand()*.132
let skin=[0xb47a55,0xf4c69e,0x7b4b36,0xe0a886,0xd78b67][Math.floor(rand()*5)]
let head=xyz(x,h+.827+k,z-.204),wobble=rand()*.06
loft(xyz(x,h+.208,z-.108),xyz(x,h+.725+k,z-.181),[[0,.157,.132],[.77,.194,.138],[1,.096,.082]],col,7,6)
for(let s of [-1,1]){
 let elbow=xyz(x+s*.216,h+.422+k,z-.32)
 rod(xyz(x+s*.142,h+.62+k,z-.17),elbow,.061,col,7,4)
 rod(elbow,xyz(x+s*.092,h+.382+k+wobble,z-.454),.038,skin,7,4)}
cube(x,h+.234,z-.33,.341,.178,.357,0x24334b,7)
oval(head,.099,.131,.111,skin,7,6)
let hat=rand()<.32
oval(xyz(x,h+.908+k,z-.198),.11,.076,.12,hat?0xe6e6db:rand()<.4?0x39251e:0x211b1b,7,6)
if(hat)cube(x,h+.886+k,z-.324,.183,.018,.136,0xdadcdb,7)
}}
for(let k=-3;k<=3;k++){
 let x=5.92*k+(k<0?-.32:.32)
 if(abs(x)>span)continue
 rod(xyz(x,2.91,.25),xyz(x,7.89,8.35),.021,0xd5d7d6)
 for(let j=0;j<10;j+=2)rod(xyz(x,2+j*.49,.25+j*.795),xyz(x,2.91+j*.49,.25+j*.795),.022,0xb6c1ce)}
for(let k=-1;k<=1;k++){
 cube(k*span*.917,7.862,8.3,span*.92,1.31,.92,0x141f2d)
 cube(k*span*.917,7.6,7.82,span*.913,.445,.18,board)
 cube(k*span*.917,8.462,7.76,span*.922,.123,.31,white)
 for(let j=0;j<10;j++)cube(k*span*.917+(j-4.5)*span*.092,8.13,7.8,.047,.62,.137,0x9eacb5)}
cube(0,7.3,8,2*span+8,.5,.66,board);cube(0,7.49,8,2*span+8,.044,.75,accent,3)
for(let j=-1;j<=1;j++){
let x=j*span*.87
cube(x,8.4,7.2,.2,4,.25,dark);cube(x,10.3,5.9,span*.85,.22,4.4,0xe9eef4)
cube(x,10.12,3.74,span*.84,.13,.16,board)
for(let k=-3;k<=3;k++)cube(x+k*.55,9.98,3.74,.43,.13,.2,white,3)}
}
for(let k of [-1,1])lightTower(k*12.1,-26)
upload(arena)
word(['MIAMI','PARIS','LONDON'][surf],[0,.012,-14.87],[1,0,0],[0,0,-1],1.037,0xdde4ec,.044)
for(let s of [-1,1]){
courtside(7.5*s,-17.22,s)
for(let k of [-1,1]){planter(s*11.06,k*10.2);cabana(10.32*s,4*k)}
let x=s*6.39
rod([x,0,0],[x,1.12,0],.057,dark);oval([x,1.12,0],.06,.03,.06,white)
for(let z of [-4,4]){
block(s*9.4,.47,z,.81,.12,3.1,white);block(s*9.78,.85,z,.08,.72,3.08,white)
for(let d of [-1.2,1.2])block(s*9.4,.23,z+d,.65,.44,.09,dark)
oval([s*9.28,.715,z],.285,.232,.58,s===1?red:dark,6)
for(let j of [-1,1]){
let x=s*9.24,d=z+j*.32
rod([x-.186,.79,d],[x,.996,d],.028,white);rod([x,.996,d],[x+.186,.79,d],.028,white)}
for(let j=0;j<3;j++){
let x=s*(8.74+.144*j)
rod([x,.01,z-.77],[x,.304,z-.77],.059,0x6ba9cb);rod([x,.125,z-.77],[x,.224,z-.77],.063,white)
rod([x,.293,z-.77],[x,.34,z-.77],.034,0x174e97)}
for(let j=0;j<3;j++)block(s*9.47,.57+j*.074,z+1.01,.48,.08,.614,j===1?accent:white)}
}
for(let x of [7.55,8.33])for(let z of [-.49,.49])rod([x,0,z],[7.94+(x-7.94)*.67,2.65,z*.7],.045,white)
for(let j=1;j<7;j++)block(7.53+j*.025,j*.32,0,.14,.05,.82,white)
block(7.95,2.1,0,.86,.13,.84,board);block(8.31,2.42,0,.1,.65,.85,board)
upload(furniture)
for(let j=0;j<32;j++){
let x=-6.39+12.78*j/32,r=x+12.78/32,h=.914+.155*(x/6.39)**2,k=.914+.155*(r/6.39)**2
face([x,.025,0],[r,.025,0],[r,k,0],[x,h,0],0x091222,2)
block((x+r)/2,(h+k)/2,0,r-x+.002,.067,.045,white,3)}
block(0,.46,0,.058,.92,.048,white,3)
upload(extras)}
$('lights').onchange=$('court').onchange=scene;scene()
