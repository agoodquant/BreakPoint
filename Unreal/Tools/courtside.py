"""Changeover furniture, television equipment and courtside details, in metres."""
import math


def build(box, rail, oval, solid, letter):
    graphite, carbon, optic = '182532', '263949', '092331'
    pearl, putty, alloy = 'e1e9e9', 'abbcc3', '9aafbd'
    teal, mint, gold = '127480', '4de0bd', 'f5a154'

    def vessel(col, x, y, z, rings, sides=14):
        vertices = []
        quads = []
        for layer, (a, b, h) in enumerate(rings):
            for i in range(sides):
                angle = i*math.tau/sides
                vertices.append((x+a*math.cos(angle), y+b*math.sin(angle), z+h))
                if layer:
                    u = (layer-1)*sides+i
                    v = (layer-1)*sides+(i+1)%sides
                    quads.append((u,v,v+sides,u+sides))
        solid(col, vertices, quads)

    def line(col, points, gauge, detail=7):
        for a, b in zip(points, points[1:]):
            rail(col, a, b, gauge, detail)

    def bottle(x, y, z, flavour):
        vessel('73b3bf',x,y,z,[(.03,.03,0),(.043,.043,.018),(.038,.038,.071),
                                (.043,.043,.127),(.039,.039,.21),(.019,.019,.24)])
        rail(flavour,(x,y,z+.079),(x,y,z+.149),.09,16)
        rail(pearl,(x,y,z+.107),(x,y,z+.122),.091,16)
        rail(flavour,(x,y,z+.232),(x,y,z+.265),.048,12)
        for k in range(4):
            r = z+.159+k*.012
            rail(putty,(x,y,r),(x,y,r+.005),.086,14)

    def kit(x, y, z, fabric, trim, yaw):
        c, s = math.cos(yaw), math.sin(yaw)
        def at(u, v, h):
            return x+c*u-s*v,y+s*u+c*v,z+h
        def shell(col, half, height, radius, delta=0):
            n = 32
            rings = [(0,.76),(.12,.94),(.31,1),(.73,.96),(.89,.89),(.97,.73),(1,.08)]
            points, faces = [], []
            for layer, (t, factor) in enumerate(rings):
                for k in range(n):
                    a=k*math.tau/n
                    u = math.copysign(abs(math.sin(a))**.61,math.sin(a))
                    v = math.copysign(abs(math.cos(a))**.61,math.cos(a))
                    points.append(at(delta+radius*(1+.12*v)*factor*v,half*factor*u,
                                     height*t*(.93+.07*u)))
                    i, j = layer*n+k,layer*n+(k+1)%n
                    if layer:
                        faces.append((i-n,j-n,j,i))
            solid(col,points,faces)
        shell(fabric,.437,.354,.201)
        shell(trim,.36,.262,.053,-.171)
        for j in (-1,1):
            line(graphite,[at(j*.175,.392*k/12,.159+.121*math.cos(k*math.pi/27))
                           for k in range(-12,13)],.024)
        for k in (-1,1):
            line(graphite,[at(-.205,k*.2,.029),at(-.202,k*.176,.219),at(-.103,k*.15,.307),
                           at(-.056,k*.101,.418),at(.029,k*.071,.443)],.037)
        rail(fabric,at(.029,-.117,.443),at(.029,.117,.443),.055)
        rail(alloy,at(-.206,.029,.272),at(-.224,.011,.235),.016)
        for j in range(3):
            rail(pearl,at(-.222,.056*j-.086,.091),at(-.219,.056*j-.05,.197),.028)

    def parasol(x, y):
        rail(alloy,(x,y,0),(x,y,2.82),.042,12)
        vessel(carbon,x,y,0,[(.35,.35,.005),(.329,.329,.06),(.12,.12,.135),(.045,.045,.14)])
        rail(graphite,(x,y,.14),(x,y,.295),.065)
        rail(carbon,(x,y,1.94),(x,y,2.083),.069)
        n=10
        def cloth(k,r):
            theta=k*math.tau/n
            t=k-math.floor(k)
            sag=math.sin(math.pi*t)
            stretch=r*(1-.036*sag)
            return (x+stretch*math.cos(theta),y+stretch*math.sin(theta),
                    2.793-.365*r+.048*r*r-.031*sag*r)
        for section in range(n):
            col='14455e' if section%2 else '153c56'
            rail(putty,(x,y,2.067),cloth(section,.79),.018)
            rail('abbcc3',(x,y,2.74),cloth(section,1.584),.018)
            panels,faces=[],[]
            for i,r in enumerate((.013,.48,.94,1.25,1.51,1.59)):
                for j in range(7):
                    panels.append(cloth(section+j/6,r))
                    a=i*7+j
                    if i>0 and j>0: faces.append((a-8,a-1,a,a-7))
            solid(col,panels,faces)
            for j in range(6):
                a,b=cloth(section+j/6,1.59),cloth(section+(j+1)/6,1.59)
                c,d=(b[0],b[1],b[2]-.152),(a[0],a[1],a[2]-.152)
                solid(col,[a,b,c,d],[(0,3,2,1)])
                rail(mint,c,d,.028)
            line(putty,[cloth(section,r) for r in (.018,.48,.94,1.25,1.51,1.59)],.013)
        rail(carbon,(x,y,2.784),(x,y,2.83),.119)
        oval(alloy,x,y,2.824,.06,.06,.041)
    def changeover(side):
        y=3.6*side
        accent=teal if side<0 else 'a62836'
        for k in (-1,1):
            # Leg frame, cross bearer, cushions and stitching.
            e=y+k*.963
            box(carbon,9.15,e,.222,.5,.085,.407)
            box(graphite,9.15,e,.03,.61,.116,.043)
            box(alloy,9.15,y+.72*k,.392,.58,1.38,.046)
        for k in range(3):
            e=y+(k-1)*.833
            box('547384',9.15,e,.462,.619,.826,.099)
            box('547384',9.43,e,.712,.11,.816,.515)
            rail(putty,(9.371,e-.399,.959),(9.371,e+.399,.959),.025)
            rail('314d65',(8.845,e-.402,.424),(8.845,e+.402,.424),.053)
        # A pleated towel hangs over the front edge.
        e=y+side*.82
        fold=[(9.21,.536),(9.041,.562),(8.857,.54),(8.831,.509),
              (8.818,.468),(8.791,.402),(8.801,.242)]
        for j in range(12):
            def point(i,k):
                a,h=fold[i]
                wrinkle=.016*math.sin(k*1.43+i*.4)
                return a+(wrinkle if i>2 else 0),e+(k-6)*.042,h+(wrinkle if i<3 else .004*k)
            for i in range(len(fold)-1):
                solid(accent if j in (1,2,9) else pearl,
                      [point(i,j),point(i+1,j),point(i+1,j+1),point(i,j+1)],
                      [(0,3,2,1),(0,1,2,3)])
        parasol(9.83,y)
        # Cooler with a hinged lid, recessed handles and individual drinks.
        u,v=8.85,y+1.79*side
        box('153c56',u,v,.326,.685,.763,.636)
        box(graphite,u,v,.042,.708,.762,.084)
        box(pearl,u,v,.658,.726,.794,.095)
        box(putty,u-.294,v,.716,.119,.236,.042)
        box(carbon,u-.351,v,.593,.036,.191,.12)
        for j in (-1,1):
            box(putty,u,v+.386*j,.517,.29,.052,.073)
        for j in range(3):
            rail(mint,(u-.35,v+j*.083-.117,.224),(u-.35,v+j*.083-.017,.391),.044)
        for i in range(3):
            bottle(u-.13+.127*i,v+math.sin(i)*.201-.073,.705,accent if i==2 else teal)
        bottle(9.049,y-.33,.516,teal)
        bottle(9.096,y-.462,.516,gold)
        kit(9.093,y-side*.862,.521,carbon,accent,.048*side)
        kit(8.37,y+side*.616,.005,accent,graphite,.169*side)
        # A second racket leans beside a bag.
        shaft=(8.52,y-.54*side,.029)
        neck=(8.74,y-.59*side,.425)
        rail(pearl,shaft,(8.645,y-.57*side,.251),.032)
        rail(graphite,(8.645,y-.57*side,.251),neck,.023)
        hoop=[(8.807+.071*math.cos(t),y-.59*side+.12*math.sin(t),.536+.15*math.cos(t))
              for t in (j*math.tau/22 for j in range(23))]
        line(accent,hoop,.019)
        for i in range(1,11):
            rail(putty,hoop[i],hoop[22-i],.0027,4)
        for i in range(11):
            rail(putty,hoop[i],hoop[11-i],.0025,4)

    def tv(x,y,yaw):
        # Long lens camera on an unattended broadcast head.
        c,s=math.cos(yaw),math.sin(yaw)
        def at(a,b,h):
            return x+a*c-b*s,y+a*s+b*c,h
        for theta in (0.,2.094,4.189):
            u,v = math.cos(theta),math.sin(theta)
            a,b=at(.45*u,.45*v,.055),at(.082*u,.082*v,1.292)
            rail(carbon,a,b,.045)
            rail(alloy,a,at(.25*u,.25*v,.724),.028)
            rail(putty,at(.35*u,.35*v,.22),at(0,0,.26),.019)
            oval(graphite,*a,.069,.058,.043)
        rail(graphite,at(0,0,1.268),at(0,0,1.445),.254,14)
        box('283c4d',x,y,1.631,.357,.397,.327)
        for a,b,k,color in ((.12,.164,.186,graphite),(.163,.193,.189,putty),
                             (.192,.445,.18,graphite),(.441,.46,.192,gold),
                             (.459,.597,.224,graphite),(.596,.605,.207,optic),
                             (.604,.612,.14,'233d56'),(.611,.615,.099,optic)):
            rail(color,at(a,0,1.682),at(b,0,1.682),k,18)
        rail(graphite,at(-.34,.084,1.822),at(.15,.084,1.822),.057)
        rail('ce493b',at(.06,0,1.79),at(.06,0,1.869),.056)
        line(graphite,[at(-.14,-.03,1.606),at(-.319,-.043,1.427),
                       at(-.162,.053,.911),at(-.079,.097,.165),at(-.38,.192,.016)],.024)

    for side in (-1,1):
        changeover(side)
        tv(-10.1,10.97*side,-side*.93)
        tv(17.65,8.37*side,-side*2.61)
        # Umpire's chair, grip rails, tablet and microphone.
        line(pearl,[(6.51,.44*side,.27),(6.53,.435*side,1.47),(6.666,.432*side,2.104),
                    (6.81,.431*side,2.322),(7.48,.431*side,2.318),(7.582,.431*side,2.064)],.035)
        box('153c56',7.22,.431*side,2.135,.65,.078,.335)
        for j in (-1,1):
            rail(alloy,(7.192+j*.43,.427*side,.461),(7.192-j*.36,.42*side,1.955),.026)
    box('153c56',6.72,0,2.343,.277,.898,.061)
    box(carbon,6.706,0,2.402,.176,.302,.066)
    box('65909f',6.706,0,2.437,.132,.279,.006)
    rail(graphite,(6.771,.351,2.372),(7.01,.153,2.832),.022)
    oval(graphite,7.01,.153,2.832,.047,.035,.031)
    for j in range(6):
        box(carbon,6.725+j*.041,0,.277+j*.282,.117,.88,.021)
    # Bottom of each net post carries the foot and crank hardware.
    for side in (-1,1):
        rail(carbon,(6.39*side,0,.007),(6.39*side,0,.047),.221,16)
        for z in (.093,.812,1.017):
            rail('547384',(6.39*side,0,z),(6.39*side,0,z+.045),.137,15)
        rail(putty,(6.394*side,0,.818),(6.537*side,0,.818),.036,10)
        rail(alloy,(6.536*side,0,.816),(6.536*side,-.056,.717),.024)
        rail(carbon,(6.536*side,-.056,.717),(6.636*side,-.056,.717),.037)
