"""Match-day sky, roof pennants and glazed hospitality suites.

All lighting is evaluated in the material. Time drives only the wind and
cloud drift. Daylight and session colour come from the court lighting rig.
"""
import unreal as ue

edit = ue.MaterialEditingLibrary
assets = ue.EditorAssetLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()
folder = '/Game/Harbour'
prop = ue.MaterialProperty
vec3 = ue.CustomMaterialOutputType.CMOT_FLOAT3


class Finish:
    def __init__(self, name, sky=False):
        path = folder + '/' + name
        if assets.does_asset_exist(path):
            self.mat = assets.load_asset(path)
            edit.delete_all_material_expressions(self.mat)
        else:
            self.mat = tools.create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())
        self.mat.set_editor_property('two_sided', True)
        self.mat.set_editor_property('shading_model', ue.MaterialShadingModel.MSM_UNLIT)
        if sky:
            self.mat.set_editor_property('is_sky', True)
        self.column = -990

    def node(self, kind, **props):
        self.column += 216
        value = edit.create_material_expression(self.mat, kind, -1248, self.column)
        for key, data in props.items():
            value.set_editor_property(key, data)
        return value

    def control(self, name):
        return self.node(ue.MaterialExpressionScalarParameter, parameter_name=name, default_value=0.)

    def shader(self, caption, inputs, code, output=prop.MP_EMISSIVE_COLOR):
        pins = []
        for key in inputs:
            pin = ue.CustomInput()
            pin.set_editor_property('input_name', key)
            pins.append(pin)
        y = 417 if output == prop.MP_WORLD_POSITION_OFFSET else -328
        shader = edit.create_material_expression(self.mat, ue.MaterialExpressionCustom, -552, y)
        kind = ue.CustomMaterialOutputType.CMOT_FLOAT1 if output == prop.MP_OPACITY else vec3
        for name, value in dict(inputs=pins, description=caption, output_type=kind, code=code).items():
            shader.set_editor_property(name, value)
        for label, source in inputs.items():
            if not edit.connect_material_expressions(source, '', shader, label):
                raise RuntimeError('Input ' + label + ' on ' + caption)
        if not edit.connect_material_property(shader, '', output):
            raise RuntimeError('Output of ' + caption)

    def save(self):
        if not assets.save_loaded_asset(self.mat, False):
            raise RuntimeError('Cannot save ' + self.mat.get_name())
        ue.log('BP_SKYLINE ' + self.mat.get_name())


def horizon():
    g = Finish('M_Horizon', sky=True)
    g.shader('High haze, cumulus and evening glow', dict(
        ViewRay=g.node(ue.MaterialExpressionCameraVectorWS),
        Seconds=g.node(ue.MaterialExpressionTime),
        Night=g.control('Night'),
        Court=g.control('Court')), """
// This background follows the lens direction. The near court is lit by
// a separate sky capture so a white cloud never changes player exposure.
struct Air {
    float hash(float2 p) {
        float3 r=frac(float3(p.xyx)*float3(.10313,.097311,.109937));
        r+=dot(r,r.yzx+33.33);
        return frac((r.x+r.y)*r.z);
    }
    float wave(float2 p) {
        float2 i=floor(p);
        float2 t=frac(p);
        t=t*t*(3.-2.*t);
        return lerp(lerp(hash(i),hash(i+float2(1.,0.)),t.x),
                    lerp(hash(i+float2(0.,1.)),hash(i+1.),t.x),t.y);
    }
    float3 masses(float2 p) {
        float2x2 spin=float2x2(1.628,-1.218,1.218,1.628);
        float2 q=mul(spin,p)+12.6;
        float2 r=mul(spin,q);
        float2 h=mul(spin,r)+4.;
        float2 k=mul(spin,h);
        float2 j=mul(spin,k)+15.;
        float a=.54*wave(p)+.247*wave(q);
        float b=.128*wave(r)+.060*wave(h)+.028*wave(k)+.013*wave(j);
        return float3(a+b,a,b);
    }
};
Air layer;
float3 ray=normalize(-ViewRay.xyz);
float y=max(.0,ray.z);
float night=saturate(Night);
float clay=1.-saturate(abs(Court-1.));
float west=saturate(Court-1.);
float t=Seconds*.0076;
float3 sun=normalize(float3(-.502,-.278,.819));
float a=saturate(dot(ray,sun));
float arc=pow(saturate(y),.66);
float rim=exp2(-11.*y);
float3 haze=lerp(float3(.68,1.06,1.49),float3(1.17,1.27,1.39),clay*.69);
float3 clear=lerp(float3(.111,.339,.745),float3(.036,.15,.488),arc);
float3 colour=lerp(clear,haze,rim)+float3(.39,.33,.229)*pow(a,6.);
float2 plane=ray.xy/(.127+y);
float2 p=plane*float2(1.34,1.73)+float2(t,-.36*t)+Court*float2(12.82,4.35);
float3 d=layer.masses(p+float2(9.73,13.19));
float scale=.608+clay*.051-west*.03;
float cumulus=smoothstep(scale-.086,scale+.058,d.x)*smoothstep(.01,.125,y);
float detail=saturate(.56+5.7*(d.z-.117)-1.38*(d.y-.37));
float3 edge=lerp(float3(.521,.739,.978),float3(1.94,2.04,2.11),detail);
float3 cloud=edge*(.83+.44*pow(a,3.));
float2 sweep=float2(plane.x+.31*plane.y,plane.y);
float cirrus=layer.wave(sweep*float2(.93,5.3)+float2(-t,-t*.6)+3.)*
             layer.wave(sweep*float2(1.71,15.52)+float2(-t,-t*.6));
colour=lerp(colour,float3(1.42,1.79,2.21),.28*smoothstep(.24,.65,cirrus));
colour=lerp(colour,cloud,cumulus);
float3 glow=float3(.65,.40,.15)*pow(a,31.)+float3(1.22,.76,.33)*pow(a,266.);
float sunDot=smoothstep(.999947,.99999,a);
colour+=(glow+52.*float3(1.,.86,.62)*sunDot)*(1.-.92*cumulus);
// A faint warm band of light pollution, then deep blue overhead.
float dusk=exp2(-7.9*y);
float3 evening=lerp(float3(.0024,.0051,.017),float3(.033,.061,.152),exp2(-3.86*y));
evening+=dusk*lerp(float3(.054,.052,.087),float3(.109,.066,.055),clay*.69);
evening+=cumulus*float3(.013,.012,.021)*(.41+detail);
evening+=smoothstep(.32,.69,cirrus)*float3(.003,.006,.011);
return lerp(colour,evening,night);
""")
    g.save()


def boxes():
    g = Finish('M_ClubGlass')
    g.shader('Recessed hospitality suites and glass', dict(
        ViewRay=g.node(ue.MaterialExpressionCameraVectorWS),
        Pane=g.node(ue.MaterialExpressionTextureCoordinate, coordinate_index=0),
        Wall=g.node(ue.MaterialExpressionTextureCoordinate, coordinate_index=1),
        Suite=g.node(ue.MaterialExpressionTextureCoordinate, coordinate_index=2),
        Night=g.control('Night'),
        Court=g.control('Court')), """
// Perspective ray-box intersection for recessed lounge interiors. UVs
// are laid out in metres so the returns stay fixed during a camera pan.
float2 wall=normalize(Wall.xy);
float2 along=float2(-wall.y,wall.x);
float3 viewer=normalize(ViewRay.xyz);
float width=max(.4,Suite.x);
float seed=Suite.y;
float3 ray=normalize(float3(-dot(viewer.xy,along),-viewer.z,max(.035,dot(viewer.xy,wall))));
float3 p=float3(Pane.x*width,Pane.y,0.);
float depth=1.56+.69*seed;
float3 span=float3(width,1.,depth);
float3 side=lerp(0.,span,step(0.,ray));
float3 dist=abs(side-p)/max(abs(ray),.00001);
float t=min(min(dist.x,dist.y),dist.z);
float3 pos=p+t*ray;
float ceiling=(dist.y<=dist.x && dist.y<=dist.z && ray.y>0.)?1.:0.;
float floorHit=(dist.y<=dist.x && dist.y<=dist.z && ray.y<0.)?1.:0.;
float rear=(dist.z<=dist.y && dist.z<=dist.x)?1.:0.;
float2 st=float2(lerp(pos.z,pos.x,rear),pos.y);
float2 aa=clamp(fwidth(st),.001,.09);
float grain=frac(seed*34.169);
float panel=abs(frac(st.x*3.42+.06*seed)-.5);
float linen=1.-.41*(1.-smoothstep(.014,.032+aa.x,panel));
float lit=lerp(.19,1.,smoothstep(.18,.34,frac(seed*9.173)));
float3 warm=lerp(float3(1.07,.543,.263),float3(.81,.754,.636),grain);
float3 paint=warm*linen*(.081+.115*st.y);
float painting=smoothstep(.1,.16,st.x)*smoothstep(.09,.17,width-st.x)*rear;
float edge=1.-smoothstep(.116,.129+aa.y,abs(st.y-.546));
paint=lerp(paint,float3(.028,.053,.073),painting*edge);
paint*=1.-.42*(1.-smoothstep(.0,.046,abs(st.y-.083)));
float lamps=abs(frac(pos.z*1.89)-.5);
float dimmer=smoothstep(.026,.116,min(pos.x,width-pos.x));
float stripLight=(1.-smoothstep(.025,.087+aa.x,lamps))*dimmer;
float recess=1.-smoothstep(.057,.084+aa.x,min(pos.x,width-pos.x));
float3 soffit=warm*(.272+.201*seed+stripLight*2.52+.49*recess);
float3 room=lerp(lerp(paint,soffit,ceiling),warm*.062,floorHit);
// A pendant and the counter pass in front of the far wall.
float scale=.53*depth/max(.03,ray.z);
float2 uv=p.xy+ray.xy*scale;
float pixel=clamp(fwidth(uv.y),.006,.073);
float dx=abs(uv.x-width*(.317+.25*grain));
float bulb=length(float2(dx,(uv.y-.805)*1.38));
if (t>depth*.53/max(.03,ray.z))
{
    float pendant=1.-smoothstep(.024,.049+pixel,bulb);
    float cable=(1.-smoothstep(.002,.006+pixel,dx))*smoothstep(.819,.84,uv.y);
    room=lerp(room,float3(.026,.021,.008),cable*.83);
    room+=warm*(2.99*pendant+.2*exp2(-23.*bulb));
    room=lerp(room,warm*.025,1.-smoothstep(.258,.281+pixel,uv.y));
}
room*=lit*lerp(.216,.84,Night);
float reflected=viewer.z*-1.;
float low=1.-smoothstep(.073,.137,reflected);
float rib=abs(frac((dot(viewer.xy,along)+.423*viewer.z)*53.)-.5);
float roof=(1.-smoothstep(.034,.052,abs(reflected-.08)))*(.068+.077*smoothstep(.33,.45,rib));
float3 sky=lerp(float3(.202,.411,.606),float3(.008,.018,.036),Night);
float3 glass=sky*(1.-.71*low)*(.52+grain*.32)+roof;
float cloud=.012*sin(23.*viewer.z+11.*viewer.x+17.*viewer.y);
glass+=cloud*float3(.63,.82,1.);
float fresnel=pow(1.-saturate(ray.z),3.);
float curtain=smoothstep(.22,.61,seed)*smoothstep(.67,.81,Pane.x)*(.58+.16*sin(Pane.x*86.));
room=lerp(room,warm*.076*lit,curtain);
float border=min(min(Pane.x,1.-Pane.x),min(Pane.y,1.-Pane.y));
float occlusion=lerp(.49,1.,smoothstep(.002,.038,border));
float3 result=glass*(.62+.54*fresnel)+room*(.88-.52*fresnel);
return max(0.,result*occlusion*lerp(1.,float3(1.16,.966,.835),saturate(Court)));
""")
    g.save()


def pennants():
    g = Finish('M_Pennant')
    uv = g.node(ue.MaterialExpressionTextureCoordinate, coordinate_index=0)
    wind = g.node(ue.MaterialExpressionTextureCoordinate, coordinate_index=1)
    time = g.node(ue.MaterialExpressionTime)
    g.shader('Cloth under tension at the hoist', dict(U=uv, Wind=wind, Seconds=time), """
float x=U.x;
float gust=1.+.28*sin(Seconds*1.72+Wind.x);
float theta=10.35*x-Seconds*5.6+Wind.x-.618*U.y;
float wave=sin(theta)+.44*sin(1.74*theta+1.6*U.y);
float up=sin(4.7*x-Seconds*2.75+Wind.x);
float3 normal=normalize(float3(-.88,.44,.0));
return (normal*(16.*wave*gust)+float3(-3.,-5.,5.94*up+4.5*wave))*x;
""", prop.MP_WORLD_POSITION_OFFSET)
    g.shader('Woven club colours in crosslight', dict(U=uv, Wind=wind,
        Seconds=time, Night=g.control('Night'), Court=g.control('Court')), """
float theta=10.35*U.x-Seconds*5.6+Wind.x-.618*U.y;
float fold=.82+.194*cos(theta)+.091*cos(1.74*theta+1.6*U.y);
float3 a=float3(.012,.096,.173);
float3 b=float3(.021,.536,.521);
float3 c=float3(1.11,1.18,1.18);
if(Court>.5){a=float3(.033,.17,.116); b=float3(1.,.601,.19);}
if(Court>1.5){a=float3(.019,.123,.092); b=float3(.56,.721,.41);}
float3 cloth=lerp(a,c,smoothstep(.24,.26,U.y));
cloth=lerp(cloth,b,smoothstep(.67,.72,U.y));
float2 flag=(U-float2(.275,.464))*float2(1.91,1.);
float stripe=abs(frac(9.67*(flag.x-.51*flag.y)+.5)-.5);
float cut=max(abs(flag.x-.51*flag.y)-.128,abs(flag.y)-.11);
float print=(1.-smoothstep(-.01,.01,cut))*(1.-smoothstep(.12,.36,stripe));
cloth=lerp(cloth,a,print);
return cloth*fold*lerp(1.077,.191,Night);
""")
    g.save()


def flood_shadows():
    g = Finish('M_FloodPrint')
    g.mat.set_editor_property('blend_mode', ue.BlendMode.BLEND_TRANSLUCENT)
    # Projected joint capsules soften as the body moves farther from the
    # court. Every light and both players share one draw call.
    ink = g.node(ue.MaterialExpressionConstant3Vector, constant=ue.LinearColor(.001, .002, .006, 1))
    if not edit.connect_material_property(ink, '', prop.MP_EMISSIVE_COLOR):
        raise RuntimeError('Missing floodlight shadow tint')
    g.shader('Penumbra of an area floodlight', dict(
        St=g.node(ue.MaterialExpressionTextureCoordinate, coordinate_index=0),
        Shape=g.node(ue.MaterialExpressionTextureCoordinate, coordinate_index=1),
        End=g.node(ue.MaterialExpressionTextureCoordinate, coordinate_index=2),
        Optical=g.node(ue.MaterialExpressionTextureCoordinate, coordinate_index=3)), """
float along=saturate(St.x/max(.01,Shape.x));
float side=length(float2(St.x-along*Shape.x,St.y));
float radius=lerp(Shape.y,End.x,along);
float width=lerp(End.y,Optical.x,along)+.53*max(fwidth(side),.5);
float blur=max(width,1.);
float alpha=1.-smoothstep(-blur,blur,side-radius);
float attenuation=saturate(1.46*radius/(radius+blur));
return alpha*Optical.y*attenuation;
""", prop.MP_OPACITY)
    g.save()


if '-FloodOnly' not in ue.SystemLibrary.get_command_line():
    horizon()
    boxes()
    pennants()
flood_shadows()
