"""Build M_Guandao_Cinders, a depth-limited smoke volume and refraction pass."""
import unreal as u

directory = '/Game/Poying/VFX/Materials'
name = 'M_Guandao_Cinders'
path = directory + '/' + name
mel = u.MaterialEditingLibrary
lib = u.EditorAssetLibrary
existing = lib.does_asset_exist(path)
if existing:
    mat = u.load_asset(path)
else:
    mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, directory, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('two_sided', True)
mat.set_editor_property('refraction_method', u.RefractionMode.RM_2D_OFFSET)

def create(kind, x, y):
    return mel.create_material_expression(mat, kind, x, y)

def custom(title, output, y, pins, code):
    if existing:
        nodes = [n for n in u.ObjectIterator(u.MaterialExpressionCustom)
                 if n.get_outer() == mat and n.get_editor_property('description') == title]
        assert len(nodes) == 1, nodes
        node = nodes[0]
    else:
        node = create(u.MaterialExpressionCustom, -610, y)
        node.set_editor_property('description', title)
        node.set_editor_property('output_type', output)
        inputs = []
        for key in pins:
            pin = u.CustomInput()
            pin.set_editor_property('input_name', key)
            inputs.append(pin)
        node.set_editor_property('inputs', inputs)
        for key in pins:
            src, port = sources[key]
            assert mel.connect_material_expressions(src, port, node, key), key
    node.set_editor_property('code', code)
    return node

base = ['Coord', 'Payload', 'Fade']
if not existing:
    color = create(u.MaterialExpressionVertexColor, -970, 0)
    sources = {
        'Coord': (create(u.MaterialExpressionTextureCoordinate, -970, -205), ''),
        'Payload': (color, ''), 'Fade': (color, 'A'),
        'SceneZ': (create(u.MaterialExpressionSceneDepth, -970, 220), ''),
        'FrontZ': (create(u.MaterialExpressionPixelDepth, -970, 430), ''),
    }

volume = custom('Cinders | smoke', u.CustomMaterialOutputType.CMOT_FLOAT4,
                -200, base + ['SceneZ', 'FrontZ'], r"""
// UV tile 1 is an optically clear shock lens. Tile 0 is a plume.
// The mesh spans the front face. Stop each ray at the nearest opaque surface.
if (Coord.x > 1.5) return float4(0,0,0,0);
float2 p = Coord*2-1;
float rr = dot(p,p);
if (rr >= 1) return float4(0,0,0,0);
float span = sqrt(1-rr);
float front = 1-span;
float back = min(1+span, (SceneZ.r-FrontZ.r)/max(1.,220*Payload.b));
if (back <= front) return float4(0,0,0,0);
struct AshField
{
    float4 hash(float4 k)
    {
        k = frac(k*.1031);
        k *= k+33.33;
        return frac((k+k)*k);
    }
    float noise(float3 pos)
    {
        float3 g = floor(pos), f = frac(pos);
        f = f*f*(3-2*f);
        float4 k = dot(g,float3(1,57,113)) + float4(0,1,57,58);
        float4 h = lerp(hash(k),hash(k+113),f.z);
        float2 h2 = lerp(h.xy,h.zw,f.y);
        return lerp(h2.x,h2.y,f.x);
    }
};
AshField field;
float t = Payload.r;
float seed = Payload.g*17;
float stepZ = (back-front)/7;
// Thin filaments shared by the whole column, breaking up the silhouette.
float3 lit = 0;
float trans = 1;
float2 curl = float2(sin(p.y*5+t*6+seed),cos(p.x*4+t*4+seed));
float2 drift = p*3.25 + curl*.31 + float2(seed,-t*1.8);
float detail = field.noise(float3(drift*4.65,seed+t*2.3))*.63 +
               field.noise(float3(drift*9.6,seed-t*3.5))*.37;
float edge = field.noise(float3(p*5.4+curl*.42+seed,t*1.8+seed)) - .50;
float profile = .74-rr+edge*.87+(detail-.5)*.75;
[unroll] for (int i=0; i<7; ++i)
{
    float z = front + (i+.5)*stepZ - 1;
    float3 q = float3(drift,z*1.36+t+seed);
    float cloud = .58*field.noise(q)+.29*field.noise(q*2.1+seed)+.13*field.noise(q*5.3+12);
    float density = saturate(profile-z*z+(cloud-.51)*2.58);
    float tau = density*density*stepZ*3.65;
    float weight = trans*(1-exp2(-tau));
    float rim = saturate(1-density+cloud*.16+edge*.29);
    float fire = (1-t)*(1-t)*rim*rim;
    float3 scatter = lerp(float3(.006,.002,.005),float3(.21,.161,.169),saturate(.12+.5*p.y+.61*edge+.47*detail-.31*density));
    scatter += float3(3.1,.33,.07)*fire*smoothstep(.22,.73,detail) + float3(.23,.023,.008)*(1-t)*saturate(.4-p.y+edge);
    lit += weight*scatter;
    trans -= weight;
}
return float4(lit/max(.001,1-trans),Fade*(1-trans)*(1-smoothstep(.7,1,rr)));
""")

lens = custom('Cinders | heat', u.CustomMaterialOutputType.CMOT_FLOAT2, 238, base, r"""
float t = Payload.r;
if (Coord.x < 1.5)
{
    float2 p = Coord*2-1;
    float2 heat = float2(sin(12*p.y+4*p.x+Payload.g*23-t*11),cos(8*p.x+3*p.y+t*7));
    return heat*.008*Fade*(1-t)*(1-smoothstep(.18,.91,dot(p,p)));
}
float2 p = (Coord-float2(2,0))*2-1;
float r = length(p);
float ripple = sin(14*p.y+7*p.x+t*15)*.025+cos(p.x*6-p.y*8-t*12)*.018;
float d = r+ripple-Payload.g;
float crest = exp2(-d*d*174)-.56*exp2(-(d+.131)*(d+.131)*132);
return (p/max(r,.01))*crest*(1-smoothstep(.86,1,r))*Fade*.038;
""")

if not existing:
    for y, prop in [(-200,u.MaterialProperty.MP_EMISSIVE_COLOR),(10,u.MaterialProperty.MP_OPACITY)]:
        mask = create(u.MaterialExpressionComponentMask, -262, y)
        assert mel.connect_material_expressions(volume,'',mask,'')
        for channel in ('r','g','b','a'):
            mask.set_editor_property(channel,(channel=='a')==(y>0))
        assert mel.connect_material_property(mask,'',prop)
    assert mel.connect_material_property(lens, '', u.MaterialProperty.MP_REFRACTION)
mel.recompile_material(mat)
assert lib.save_loaded_asset(mat, False)
u.log('POYING_CINDERS '+path)
