const $=id=>document.getElementById(id),resize=()=> $('stage').style.transform='translate(-50%,-50%) scale('+Math.min(innerWidth/1440,innerHeight/900)+')';onresize=resize;resize()
const roster=`Roger Federer|96 96 94 99 99
Rafael Nadal|89 98 99 98 90
Novak Djokovic|92 94 99 99 90
Carlos Alcaraz|92 98 99 95 95
Jannik Sinner|95 99 94 98 85
Stan Wawrinka|93 99 85 92 85
Andy Roddick|99 96 86 84 83
Andy Murray|91 89 98 98 92
Andre Agassi|86 95 91 99 82
Pete Sampras|99 94 91 91 99
Alexander Zverev|97 95 90 94 84
Daniil Medvedev|96 91 95 96 78
Juan Martín del Potro|96 99 83 92 84
Dominic Thiem|92 98 93 91 84
Jo-Wilfried Tsonga|96 97 89 86 93
Marin Čilić|96 96 84 91 85
Grigor Dimitrov|91 91 94 90 94
Stefanos Tsitsipas|94 94 91 87 93
David Ferrer|80 86 98 96 81
Kei Nishikori|82 91 96 96 87
Gaël Monfils|93 95 99 83 85
Milos Raonic|99 95 77 86 92
John Isner|99 93 71 85 89
Ben Shelton|98 97 90 82 89
Taylor Fritz|96 96 85 91 83
Alex de Minaur|83 85 99 94 86
Casper Ruud|90 94 93 92 82
Andrey Rublev|91 98 91 87 78
Holger Rune|91 93 94 89 87
Jack Draper|95 95 90 88 84
Frances Tiafoe|92 93 93 84 91
Tommy Paul|88 90 96 91 89
Lorenzo Musetti|86 88 93 93 94
Félix Auger-Aliassime|96 95 92 85 86
Denis Shapovalov|94 97 92 80 91
Alexander Bublik|97 91 85 83 96
Flavio Cobolli|88 92 94 86 82
Arthur Fils|92 97 94 85 84
Rafael Jódar|89 94 89 89 82
Matteo Berrettini|98 98 82 84 88
Hubert Hurkacz|98 91 86 87 92
Cameron Norrie|85 85 95 93 81
Diego Schwartzman|74 85 97 96 81
Karen Khachanov|94 96 86 87 82
Roberto Bautista Agut|85 88 92 95 81
Fabio Fognini|83 91 92 94 90
Lucas Pouille|90 91 89 87 87
David Goffin|81 86 95 96 82
Pablo Carreño Busta|86 88 91 94 83
Jack Sock|93 97 86 81 96
Kevin Anderson|98 94 79 87 88
Ernests Gulbis|95 97 84 81 83
Juan Mónaco|83 87 94 89 79
Jürgen Melzer|89 91 89 86 95
Mardy Fish|94 90 87 90 94
Nicolás Almagro|93 96 85 86 79
Janko Tipsarević|88 91 91 91 82
Fernando Verdasco|93 98 89 83 85
Robin Söderling|96 99 81 86 80
Gilles Simon|82 82 95 97 80
Richard Gasquet|87 90 88 94 92
Mikhail Youzhny|86 89 90 92 90
James Blake|92 98 95 83 86
Fernando González|93 99 87 83 85
Tommy Robredo|86 89 92 91 83
Mario Ančić|96 92 86 85 95
Radek Štěpánek|90 85 87 92 98
Marcos Baghdatis|89 92 90 91 85
Tomáš Berdych|95 98 84 92 85
Nikolay Davydenko|83 92 96 97 82
Ivan Ljubičić|97 92 82 91 88
David Nalbandian|85 93 90 98 89
Tommy Haas|91 92 89 93 92
Lleyton Hewitt|84 86 99 97 90
Marat Safin|96 99 87 92 88
Juan Carlos Ferrero|87 93 94 94 84
Gastón Gaudio|82 90 89 94 85
Guillermo Coria|78 85 98 96 84
Guillermo Cañas|82 87 95 92 81
Goran Ivanišević|99 94 83 84 94`.trim().split('\n').map(l=>{let [name,a]=l.split('|');return {name,a:a.split(' ').map(Number)}})
const pick=i=>$(i).selectedIndex,profile=i=>roster[+$('p'+i).value]
for(let i of [0,1]){
let sel=$('p'+i);roster.map((r,j)=>j).sort((a,b)=>a<10||b<10?a-b:roster[a].name.localeCompare(roster[b].name)).forEach(j=>sel.add(new Option(roster[j].name,j)))
sel.value=i;sel.onchange=()=>$('s'+i).innerHTML=profile(i).a.map((v,j)=>'<span>'+['SERVE','POWER','SPEED','AIM','NET'][j]+'<b>'+v+'</b><i><u style="width:'+v+'%"></u></i></span>').join('');sel.onchange()}
$('count').textContent=roster.length+' skill profiles　 •　 offline edition'
