"""Venue-specific architecture. All dimensions use the court's metre grid.

Build the outer tiers, perimeter and brand marks separately from the seating
bowl. The engine batches each location into one vertex-coloured furniture mesh.
"""
import math
import random

TAU = math.tau
BONE = 'f6f3e5'
GOLD = 'edbf62'
HULL = '163d52'
STEEL = 'aebbc0'
INK = '162337'


def build(name, box, rail, oval, solid, lettering):
    rng = random.Random(4235)
    light_rng = random.Random(646)
    details = []
    clay = name == 'Solana'
    grass = name == 'Westmere'
    hard = name == 'Harbour'
    trim = GOLD if clay else 'e0ca88' if grass else '40d5d0'
    frame = 'ac7249' if clay else '1d513e' if grass else '708494'
    plaster = 'f6d9b4' if clay else 'ede3c9' if grass else 'bcc9cf'
    dark = '123b39' if clay else '14372c' if grass else '12314b'

    def face(color, vertices):
        solid(color, vertices, [tuple(range(len(vertices)))])

    def circle(color, origin, a, b, radius, width, steps=28):
        def point(i):
            angle = i*TAU/steps
            return tuple(c+radius*(x*math.cos(angle)+y*math.sin(angle))
                         for c,x,y in zip(origin,a,b))
        for i in range(steps):
            rail(color,point(i),point(i+1),width,5)

    def evergreen(x,y,base,size,r=1.):
        # A dark crown closes the silhouette. Sprays of needles grow
        # outward from staggered tiers with sunlit tips and uneven edges.
        leaf=random.Random(int(abs(x*8221+y*6113)+size*629))
        phase=leaf.random()*TAU
        rail('685541',(x,y,base),(x,y,base+.86*size),size*.034)
        def spread(h,angle):
            width=math.sin(math.pi*min(1.,max(0.,(h-.047)/.956)))**.39
            cone=1.27-h*.65
            lobe=1.+.098*math.cos(angle*5.+h*12.+phase)+.066*math.cos(angle*8.+phase)
            return size*.146*r*width*cone*lobe
        def tip(h,angle,fraction):
            d=spread(h,angle)*fraction
            a=x+math.cos(angle)*d+.026*size*h*math.sin(phase+2.*h)
            b=y+math.sin(angle)*d+.027*size*h*math.cos(phase+1.85*h)
            return a,b,base+size*h
        deep=['162d22','183427','1a3c2d','203e2a','27462e','1b382b']
        mid=['284731','25432e','305534','376038','476439','3a5831']
        light=['336039','36633f','477947','597b3d','4c713c','537947']
        count=16
        for layer in range(14):
            t=.061+layer*.065
            for i in range(count):
                a=i*TAU/count+phase
                b=a+TAU/count
                face(leaf.choice(deep),[tip(t,a,.79),tip(t,b,.79),
                     tip(t+.065,b,.79),tip(t+.065,a,.79)])
        for j in range(17):
            high=.088+.0505*j
            count=18 if j<12 else 14
            for i in range(count):
                a=(i+leaf.uniform(-.23,.23))*TAU/count+j*.87
                height=high+leaf.uniform(-.017,.018)
                extent=leaf.uniform(.916,1.22)
                root=tip(height,a,.628)
                left=tip(height+.052,a-.237,extent*.847)
                right=tip(height+.042,a+.254,extent*.825)
                middle=tip(height+.041,a,extent)
                top=tip(min(.998,height+leaf.uniform(.083,.133)),a+.114,extent*.906)
                shade=leaf.choice(mid if j>2 else deep)
                face(shade,[root,left,middle,right])
                face(leaf.choice(light if (j>6 and i%4) else mid),[left,top,right,middle])
                for s in (-1,1):
                    edge=tip(min(.999,height+leaf.uniform(.07,.105)),
                             a+s*leaf.uniform(.085,.29),extent*leaf.uniform(.99,1.18))
                    face(leaf.choice(light if (j>3 and i%3) else mid),
                         [left if s<0 else right,middle,edge])

    def flowers(x,y,side,span,base,facing):
        # Compact boxes of trailing flowers below the balustrade.
        def pos(d,r):
            return (x+d,y+r*facing) if side else (x+r*facing,y+d)
        w,h = (span,.263) if side else (.263,span)
        box(dark,x,y,base+.082,w,h,.164)
        box(frame,x,y,base+.155,w+.023,h+.023,.033)
        points=int(span*6)
        for k in range(points):
            u=span*((k+.32)/points-.5)
            a,b=pos(u,rng.uniform(-.1,.1))
            oval(rng.choice(['214231','376137','6d8041']),a,b,base+.227,.17,.193,rng.uniform(.092,.175))
            for _ in range(2):
                a,b=pos(u+rng.uniform(-.069,.069),rng.uniform(-.07,.19))
                col=rng.choice(['e2cebd','832942','a64152'] if clay else
                               ['ead3df','efe9f3','9b59a7','f2ede2','62447a'])
                oval(col,a,b,base+rng.uniform(.278,.396)-(.045 if clay else 0),.055,.06,.048)

    for s in [-1,1]:
        yaw = 0 if s==1 else math.pi
        def mark(x,z,d=0.):
            return x*s,s*(18.768-d),z
        if hard:
            lettering('HARBOUR   CLUB',*mark(.46,1.373),.694,BONE,yaw)
            for u in range(3):
                rail(trim,mark(-3.63+u*.207,1.127),mark(-3.32+u*.207,1.623),.117)
        elif clay:
            # A matte linen fascia in the central bay. Keep the lower
            # court wall dark, especially at the height of a ball in flight.
            box('172b28',*mark(0,1.924,.064),10.14,.096,.969)
            box('dacfb9',*mark(0,1.93,.123),10.025,.032,.84)
            lettering('S O L A N A',*mark(0,1.93,.158),.733,'143632',yaw)
            for sign in [-1.,1.]:
                x=sign*3.918
                box('164739',*mark(x,1.93,.149),.931,.019,.838)
                circle('efe0ba',mark(x,1.93,.18),(s,0,0),(0,0,1),.116,.03)
                for k in range(12):
                    a=k*TAU/12
                    def ray(d):
                        return mark(x+d*math.sin(a),1.93+d*math.cos(a),.178)
                    rail('efe0ba',ray(.17),ray(.312 if k%2==0 else .24),.032)
                lettering('BREAK  POINT',*mark(sign*2.53,.687,.049),.244,'a1ad9e',yaw)
        else:
            lettering('WESTMERE',*mark(.521,1.373),.849,BONE,yaw)
            for d in [-1,1]:
                # Crossed wooden rackets.
                x=-2.845
                circle(trim,mark(x+d*.156,1.553),(.122*s,0,-.081*d),(.128*d*s,0,.186),1,.044,16)
                rail(trim,mark(x+d*.063,1.421),mark(x-d*.232,.981),.048)
                rail(BONE,mark(x-d*.151,1.112,.003),mark(x-d*.236,.972,.003),.069)
        # Flanking screens, a variable-width fascia and protective skirting.
        for end in [True,False]:
            dist=18.85 if end else 11.85
            length=23.69 if end else 37.54
            def at(u,d,z):
                return (u,(dist+d)*s,z) if end else ((dist+d)*s,u,z)
            def slab(col,u,d,z,w,t,h):
                box(col,*at(u,d,z),w if end else t,t if end else w,h)
            def detail(role,u,d,z,w,h):
                # Keep window centres, roof attachments and their inward wall
                # normals with the building that authored them.
                normal=(0,-s) if end else (-s,0)
                details.append((role,*at(u,d,z),*normal,w,h,light_rng.random()))
            def rod(col,a,b,thickness):
                rail(col,at(*a),at(*b),thickness)
            if hard:
                # Staggered fins at each end of the long player boards.
                for e in [-1,1]:
                    for j in range(8):
                        u=(length*.5-.17-j*.112)*e
                        for z in [.58,1.28,1.98]:
                            rod([HULL,'1b5570','2c7089','246581'][j%4],
                                (u-.162,-.024,z-.312),(u+.15,-.024,z+.314),.051)
                slab('2f7590',0,-.033,2.312,length,.024,.027)
                for j in range(-int(length/3),int(length/3)+1):
                    slab('164366',j*1.48,-.021,.335,1.43,.028,.02)
            else:
                # Moulded, timber rail at the edge of the seating bowl.
                rim,lip,joint=('7c8175','38433f','263430') if clay else (plaster,trim,frame)
                for h,z,c in [(.094,2.572,rim),(.045,2.459,lip),(.072,2.391,joint),
                              (.092,.211,joint),(.021,.32,lip)]:
                    slab(c,0,-.069,z,length,.069,h)
                for j in range(13):
                    u=(j-6)*length/13
                    slab(dark,u,-.021,1.305,.022,.029,1.98)
                for e in [-1,1]:
                    for j in range(2):
                        u=e*((9.638-4.47*j) if end else (12.795-5.7*j))
                        if clay and end and j: continue
                        slab(joint,u,-.05,1.312,.179,.117,2.163)
                        slab(lip if clay else plaster,u,-.119,1.312,.033,.024,2.156)
                    for u in ([4.25,9.9] if end else [4.16,12.74,17.29]):
                        flowers(*at(e*u,-.071,0.)[:2],end,2.96,2.55,-s)

            # Recessed entrance portals connecting the concourse to the upper tier.
            # The end camera lives below and inside this ring.
            if not end:
                # Fill each return up to the roof. A diagonal LED scoreboard
                # hangs from the rails in front of this fluted timber wall.
                for e in [-1.,1.]:
                    slab(dark,e*23.419,9.962,8.835,10.66,.53,3.972)
                    slab(dark,e*17.265,9.986,8.603,1.952,.35,4.152)
                    for k in range(8):
                        slab(frame,e*(16.471+.212*k),9.786,8.73,.094,.135,3.751)
                    for z in (7.12,9.81,10.36):
                        slab(plaster,e*17.21,9.65,z,1.98,.247,.086)
                    # The concourse rounds the corner behind the display.
                    def corner(u,z,depth=.0):
                        return (s*(20.038+.5*u+.866*depth),e*(24.014-.866*u+.5*depth),z)
                    face(dark,[corner(-5.64,6.7),corner(3.905,6.7),corner(3.905,10.78),corner(-5.64,10.78)])
                    for stripe in range(48):
                        u=-5.5+.198*stripe
                        rail(frame,corner(u,6.761,-.036),corner(u,10.7,-.036),.055,5)
                    for z in (6.974,9.978,10.47):
                        rail(plaster,corner(-5.59,z,-.083),corner(3.75,z,-.083),.147,6)
                    for k in range(31):
                        m=e*(18.39+.3365*k)
                        slab(frame,m,9.576,8.836,.228,.207,3.654)
                        slab(plaster,m,9.448,8.836,.045,.027,3.649)
                    for z in (7.13,9.88,10.336):
                        slab(plaster,e*23.43,9.521,z,10.827,.42,.121)
                    for i in (-1.,1.):
                        a=(s*(19.037+i*1.289),e*(23.435-i*2.233),9.604)
                        rail(STEEL,a,(a[0],a[1],10.816),.102,8)
            setback=10.013
            for j in range(-5,6):
                u=j*3.64
                if not end and abs(u)>16.8: continue
                slab(frame,u,setback,8.36,3.607,.21,3.87)
                slab(dark,u,setback-.128,8.56,3.405,.14,2.836)
                detail(0,u,setback-.211,8.414,3.344,2.41)
                for sign in [-1,1]:
                    slab(plaster,u+1.676*sign,setback-.187,8.55,.162,.233,3.928)
                    slab(STEEL,u+.811*sign,setback-.222,8.413,.043,.057,2.51)
                slab(plaster,u,setback-.228,7.189,3.51,.348,.119)
                slab(plaster,u,setback-.228,9.69,3.55,.345,.171)
                slab(trim,u,setback-.23,9.17,3.308,.084,.063)
                slab(frame,u,setback-.223,7.426,.066,.097,2.14)

            # Continue each sideline to the rear facade. The angled score
            # display hides the joint on the lower floor, but the upper
            # lounge and its eaves must meet above the display as well.
            half=20.67 if end else 25.813 if hard else 23.819
            if hard:
                # Slender glass skyboxes with chamfered spandrels, deep eaves,
                # handrails and the suspension system above the canopy.
                slab('355674',0,8.75,12.39,2*half,3.9,3.45)
                count=8 if end else 10
                for n in range(-count,count+1):
                    step=2*half/(2*count+1)
                    slab(rng.choice(['345777','617e93','597687','496d84']),
                         n*step,6.77,12.528,step-.05,.19,2.654)
                    detail(0,n*step,6.655,12.528,step-.081,2.609)
                    slab('e0e7e9',n*step-.5*step,6.61,12.51,.053,.217,2.783)
                    slab('1d3847',n*step,6.602,13.53,step,.162,.041)
                    slab('a7b9bd',n*step,6.62,11.325,step,.26,.051)
                for z in [10.854,14.11]:
                    slab(HULL,0,7.324,z+(.0 if end else .024),2.07*half,6.29,.211)
                    slab(STEEL,0,4.144,z,2.07*half,.182,.144)
                    slab(trim,0,4.031,z,2.07*half,.048,.043)
                for j in (range(-3,4) if end else range(-4,5)):
                    u=j*5.56
                    rod(STEEL,(u,5.49,10.812),(u,8.07,16.368),.134)
                    rod(STEEL,(u,9.81,14.25),(u,8.07,16.368),.137)
                    for d,z in [(4.2,14.2),(3.87,10.724),(10.082,11.033)]:
                        rod('8398a5',(u,8.07,16.368),(u,d,z),.047)
            elif clay:
                # Terracotta ridges and radiating voussoirs above a limestone loggia.
                slab('c99873',0,7.5,12.807,2*half,4.85,4.294)
                for j in range(-6,7):
                    step=2*half/13
                    m=step*j
                    r=step*.34
                    slab(plaster,m,4.93,12.46,step-.013,.325,3.94)
                    slab('372c29',m,4.725,11.986,2*r,.145,1.961)
                    detail(0,m,4.638,11.986,1.95*r,1.92)
                    for k in range(14):
                        a=k*math.pi/14
                        b=a+math.pi/14
                        def v(t,R,d):
                            return at(m+R*math.cos(t),d,12.966+R*math.sin(t))
                        face('473533',[v(a,0,4.626),v(a,r+.01,4.625),v(b,r+.01,4.625)])
                        face(['bd8f6a','d3a67f'][k%2],[v(a,r,4.607),v(a,r+.186,4.607),
                             v(b,r+.186,4.607),v(b,r,4.607)])
                    slab('bc9267',m,4.545,11.771,.038,.107,1.658)
                    slab('462e26',m,4.237,11.65,step,.06,.072)
                    for k in range(13):
                        slab('77533d',m+(k-6)*step/13,4.237,11.18,.037,.043,.956)
                    if j%2==0:
                        slab('a74323',m,4.061,13.97,step-.064,2.78,.122)
                        slab('e69750',m,2.69,13.91,step-.063,.083,.173)
                for j in range(8):
                    slab(['b6512e','cb6c46','b95136'][j%3],0,4.31+j*.476,14.997+j*.173,
                         2*half+.53,.61,.218)
                for d in [-1.,1.]:
                    evergreen(*at(half*.804*d,4.45,10.72),6.1)
                    evergreen(*at(half*.847*d,4.92,10.72),5.6)
            else:
                # Cream gables, slate roof, striped blinds and painted timber.
                slab(plaster,0,8.,12.279,2*half,6.215,3.246)
                for j in range(-5,6):
                    step=2*half/11
                    m=step*j
                    slab('37575b',m,4.824,12.034,step-.265,.223,2.23)
                    detail(0,m,4.694,12.034,step-.303,2.191)
                    for d in [-1.,1.]:
                        slab(dark,m+d*step*.485,4.657,12.369,.192,.294,3.476)
                        slab(dark,m+.52*d,4.65,12.032,.07,.134,2.414)
                    slab('958b76',m,4.656,12.227,step-.1,.168,.061)
                    for k in range(11):
                        u=m+step*(k-5)/11
                        col=BONE if k%2==0 else '316850'
                        rod(col,(u,4.737,13.673),(u,3.151,12.968),step/10.64)
                        slab(col,u,3.155,12.815,step/11.034,.096,.281)
                    slab(BONE,m,4.263,11.612,step,.122,.093)
                    for k in range(13):
                        slab(BONE,m+(k-6)*step/13,4.263,11.18,.077,.07,.756)
                for j in range(10):
                    slab(['213d3b','3b5253','344548'][j%3],0,4.23+j*.436,14.021+j*.264,
                         2*half+.7,.611,.299)
                if end:
                    slab(frame,0,4.52,15.83,6.37,5.011,3.666)
                    slab(plaster,0,1.973,15.888,6.055,.205,3.375)
                    for k in range(14):
                        slab('344548',0,4.024,17.786+k*.186,6.746-.469*k,5.59,.258)
                    # A clock face with hour markers, glass bezel and brass hands.
                    circle(dark,at(0,1.814,15.85),(1.,0,0),(0.,0,1.),1.376,.147,44)
                    for k in range(12):
                        a=k*TAU/12
                        def tick(r):
                            return r*math.sin(a),1.784,15.85+r*math.cos(a)
                        rod(dark,tick(.996),tick(1.214),.088 if k%3 else .119)
                    rod(dark,(0,1.727,15.85),(-.879*s,1.727,16.429),.077)
                    rod(dark,(0,1.708,15.85),(.526*s,1.708,16.214),.106)
                    rod(GOLD,(0,1.585,15.85),(0,1.777,15.85),.163)
                for d in [-1,1]:
                    for k in range(4):
                        evergreen(*at(d*(half+.07-1.097*k),7.91,10.74),rng.uniform(5.77,8.94),1.7)

            # Rippling club pennants on individual roof staffs.
            for j in [-2,-1,1,2]:
                u=j*8.26
                pole=19.69 if not hard else 18.842
                rod(STEEL,(u,7.442,13.99),(u,7.442,pole+.07),.063)
                detail(1,u,7.442,pole,2.028,1.052)
    return details
