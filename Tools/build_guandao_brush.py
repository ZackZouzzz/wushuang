"""Build just the Guandao brush material via UE's PythonScript commandlet."""
import unreal as u

directory = '/Game/Poying/VFX/Materials'
name = 'M_Guandao_Brush'
mel = u.MaterialEditingLibrary
lib = u.EditorAssetLibrary
path = directory + '/' + name
existing = lib.does_asset_exist(path)
if existing:
    mat = u.load_asset(path)
    # This material may be referenced by a class default object. Edit the
    # existing expression in place so its pins remain bound during rebuild.
    nodes = [n for n in u.ObjectIterator(u.MaterialExpressionCustom) if n.get_outer() == mat]
    assert len(nodes)==1, nodes
    node = nodes[0]
else:
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, directory, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('two_sided', True)
    uv = mel.create_material_expression(mat, u.MaterialExpressionTextureCoordinate, -900, -130)
    vc = mel.create_material_expression(mat, u.MaterialExpressionVertexColor, -900, 130)
    node = mel.create_material_expression(mat, u.MaterialExpressionCustom, -580, -90)
    node.set_editor_property('description', 'Guandao | crimson plasma / ember / sparks')
    node.set_editor_property('output_type', u.CustomMaterialOutputType.CMOT_FLOAT4)
    inputs = []
    for key in ('Coord', 'Tint', 'Fade'):
        pin = u.CustomInput()
        pin.set_editor_property('input_name', key)
        inputs.append(pin)
    node.set_editor_property('inputs', inputs)
node.set_editor_property('code', r"""
// Each strip has its own UV tile. Noise follows its curved tangent in mesh space.
float layer = floor(Coord.x * 0.5);
float x = saturate(Coord.x - 2.0 * layer);
float y = Coord.y;
float2 c = float2(x,y)*2-1;
float3 col = Tint;
float a = Fade;
if (layer > 5.5)
{
    // A polar flow field; the winding rate changes with radius, so hot plasma
    // curls into a dark core while its outer edge breaks into filaments.
    struct PlasmaField
    {
        float hash(float2 p)
        {
            float3 q = frac(p.xyx*float3(.1031,.1030,.0973));
            q += dot(q, q.yzx+33.33);
            return frac((q.x+q.y)*q.z);
        }
        float noise(float2 p)
        {
            float2 g=floor(p), b=frac(p);
            b=b*b*(3-2*b);
            return lerp(lerp(hash(g),hash(g+float2(1,0)),b.x),
                        lerp(hash(g+float2(0,1)),hash(g+1),b.x),b.y);
        }
        float cloud(float2 p)
        {
            return noise(p)*.56 + noise(p*2.16+3)*.27 + noise(p*4.51+11)*.12 + noise(p*9.2)*.05;
        }
    };
    PlasmaField field;
    float r=length(c);
    float phase=Tint.r*9.0;
    float spin=phase - 4.8*log(.18+r);
    float2 q=float2(dot(c,float2(cos(spin),-sin(spin))),dot(c,float2(sin(spin),cos(spin))));
    float nebula=field.cloud(q*4.0+float2(phase*.12,0));
    float sparks=field.cloud(q*14+float2(0,phase*.13));
    float eddy=field.cloud(c*7.5+q*1.45+float2(-phase*.32,phase*.27));
    float ashNoise=field.cloud(c*23+q*3.6+float2(phase*.21,phase*.31));
    float warpR=r+(nebula-.5)*.27+(sparks-.5)*.089+(eddy-.5)*.19;
    float stream=.5+.5*sin(102*warpR+nebula*14+phase);
    float inner=lerp(.18,.245,Tint.g);
    float ring=abs(warpR-inner-.109);
    float density=saturate(1-ring*3.45+(nebula-.5)*.98+(sparks-.5)*.64);
    float flare=exp2(-abs(r-inner-.045)*29);
    float heat=density*(.52+stream*.29+sparks*.57);
    float3 flame=float3(.038,.001,.009)+float3(2.8,.035,.018)*heat*heat;
    flame+=float3(6.0,.78,.49)*pow(heat,6)*.34;
    flame+=float3(3.3,.29,.23)*flare;
    float black=smoothstep(inner-.022,inner+.022,r+.036*(nebula-.5));
    float mist=saturate(.55+(eddy-.5)*2+(sparks-.5)*.98+(nebula-.5)*1.35);
    float soot=smoothstep(.26,.62,r)*smoothstep(.32,.8,1.0-mist);
    float3 ash=float3(.016,.008,.016)+float3(.38,.012,.023)*mist*mist*(.45+ashNoise);
    float strand=pow(saturate(.17+(sparks-.5)*2.25+.27*stream+mist*.23),6);
    ash+=float3(2.8,.12,.061)*strand*smoothstep(.25,.72,ashNoise);
    ash+=float3(.18,.026,.037)*smoothstep(.44,.8,ashNoise+eddy-.5);
    float3 outer=lerp(flame,ash,saturate(soot+smoothstep(.33,.72,warpR+.11*(ashNoise-.5))));
    float3 core=float3(.003,.0001,.002)+float3(1.26,.034,.029)*pow(saturate(r/inner),5);
    col=lerp(core,outer,black);
    col+=float3(.91,.035,.025)*exp2(-abs(r-inner)*36);
    float dist=r+.23*(.51-mist)+.096*(.5-ashNoise);
    if (Tint.g > .5)
    {
        // The finishing wave tears into diagonal ridges, with a broken white seam
        // on the advancing edge and a rolling shadow over the receding side.
        float2 v = c + float2(.13*(eddy-.5),.18*(ashNoise-.5)+.22*(nebula-.5));
        float roll = length(float2(v.x*.88,v.y))+.12*v.x;
        float seam = abs(roll-.31+.068*sin(v.x*9+phase));
        float teeth = field.cloud(q*35+c*14+float2(-phase*.19,phase*.27));
        float bank = smoothstep(.28,.63,eddy*.5+nebula*.27+.32*teeth+.14*v.y);
        float bristle = smoothstep(.38,.72,.59*sparks+.41*teeth+.21*stream);
        float blaze = exp2(-seam*14)*(.27+bristle*1.5)*(.22+bank*1.13);
        float3 coal = float3(.008,.003,.008)+float3(.12,.009,.004)*bank;
        float3 wash = lerp(coal,outer,.15+.57*bank);
        col = wash*(.27+bristle*.95)+float3(6.3,.42,.071)*blaze;
        col += float3(8,3.2,1.74)*smoothstep(.66,1.55,blaze);
        dist += .17*(.5-teeth);
        black = smoothstep(.075,.255,roll);
    }
    // Blue carries height relative to the local floor, encoded across 24 metres.
    a*=smoothstep(.505,.541,Tint.b+.011*(eddy-.5)+.009*(ashNoise-.5));
    a*=lerp(1,black,Tint.g*.36)*(1-smoothstep(.54,.99,dist))*(1-smoothstep(.84,1,r));
}
else if (layer < 0.5 || layer > 4.5)
{
    // Warped lengthwise grain. The edge stays legible while the wash tears away.
    float warp = sin(11*x + 7*y)*.029 + sin(20*x - 11*y)*.014 + sin(32*x + 14*y)*.008;
    float v = y + warp * (1-y);
    float2 p = float2(x*5, v*42);
    float2 i = floor(p);
    float2 f = frac(p); f=f*f*(3-2*f);
    float4 h = frac(dot(i,float2(.1031,.11369)) + float4(0,.1031,.11369,.21679));
    h = frac((h*37.1+19.37)*h*29.3);
    float n = lerp(lerp(h.x,h.y,f.x),lerp(h.z,h.w,f.x),f.y);
    float fibres = .5+.5*sin(v*209 + 4*sin(v*53 + x*5)+x*12);
    float grain = n*.74 + fibres*.26;
    float cut = smoothstep(.03,.15, v + .55*grain + x*.14 - .44);
    float edge = .856 + .022*sin(x*13) + .008*sin(37*x);
    float edgeLight = 1-smoothstep(.008,.037,abs(v-edge));
    float sheen = exp2(-38*abs(v-edge));
    float nick = smoothstep(.4,.88,grain)*smoothstep(.25,.65,v);
    float thread = (1-smoothstep(.006,.019,abs(v-.68-.05*sin(x*7)))) * smoothstep(.33,.68,grain);
    float lift = saturate(.18 + .7*grain + .32*sin(x*3.14));
    float3 ink = float3(.009,.0008,.003);
    float3 lacquer = float3(1.45,.006,.016);
    float3 fire = float3(6.8,.11,.024);
    if (layer > 4.5) { ink=float3(.095,.025,.006); lacquer=float3(1.42,.014,.006); fire=float3(6.2,.46,.059); }
    float3 wash = lerp(ink, lacquer, smoothstep(.44,.82,v+.25*(grain-.6)) * lift);
    col = wash + fire * (nick*.65 + sheen*.8 + .2*thread);
    col += float3(13,2.5,1.62)*(edgeLight + .73*thread);
    float rim = smoothstep(.85, .99, v);
    a *= smoothstep(.035,.33,x+.16*(grain-.55))*(1-smoothstep(.86,1,x))*(1-rim)*cut;
    a *= saturate(.70+.37*grain+edgeLight+thread);
}
else if (layer < 1.5)
{
    float t = saturate(1-abs(c.y));
    a *= t*t * smoothstep(0,.17,x) * (1-smoothstep(.78,1,x));
    col *= 11.8;
}
else if (layer < 2.5)
{
    float d = abs(c.x)+abs(c.y);
    a *= 1-smoothstep(.45,1,d);
    col *= 8.5;
}
else if (layer < 3.5)
{
    float r2 = dot(c,c);
    a *= exp2(-6*r2)*(1-smoothstep(.6,1,r2));
    col *= 6.7;
}
else
{
    float r = length(c)+.13*sin(12*c.x+sin(c.y*8))+.088*sin(c.y*15+cos(c.x*9));
    r+=.056*sin(c.y*34+cos(c.x*26))+.035*cos(c.x*48+sin(c.y*68));
    col += float3(.34,.012,.005)*exp2(-abs(r-.56)*13);
    a *= (1-smoothstep(.15,.94,r))*(1-smoothstep(.81,1,length(c)));
}
return float4(col,saturate(a));
""")
if not existing:
    for src, port, pin in [(uv,'','Coord'),(vc,'','Tint'),(vc,'A','Fade')]:
        assert mel.connect_material_expressions(src,port,node,pin), pin
    for y, prop in [(-120,u.MaterialProperty.MP_EMISSIVE_COLOR),(120,u.MaterialProperty.MP_OPACITY)]:
        mask=mel.create_material_expression(mat, u.MaterialExpressionComponentMask, -240,y)
        assert mel.connect_material_expressions(node,'',mask,'')
        for channel in ('r','g','b','a'):
            mask.set_editor_property(channel,(channel=='a')==(y>0))
        assert mel.connect_material_property(mask,'',prop)
mel.recompile_material(mat)
assert lib.save_loaded_asset(mat,False)
u.log('POYING_GUANDAO_BRUSH '+path)
