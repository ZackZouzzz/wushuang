"""Generate the wet drill court surface and shared vertex-tinted masonry."""
import unreal as u

directory = '/Game/Poying/VFX/Materials'
mel = u.MaterialEditingLibrary
lib = u.EditorAssetLibrary

def surface(name):
    path = directory + '/' + name
    exists = lib.does_asset_exist(path)
    if exists:
        asset = u.load_asset(path)
    else:
        asset = u.AssetToolsHelpers.get_asset_tools().create_asset(name,directory,u.Material,u.MaterialFactoryNew())
    return asset, exists

def custom(title, kind, y, pins, code):
    if exists:
        nodes = [n for n in u.ObjectIterator(u.MaterialExpressionCustom)
                 if n.get_outer() == mat and n.get_editor_property('description') == title]
        assert len(nodes) == 1, nodes
        node = nodes[0]
    else:
        node = mel.create_material_expression(mat, u.MaterialExpressionCustom,-550,y)
        node.set_editor_property('description',title)
        node.set_editor_property('output_type',kind)
        args=[]
        for key in pins:
            arg=u.CustomInput()
            arg.set_editor_property('input_name',key)
            args.append(arg)
        node.set_editor_property('inputs',args)
        for pin,(src,port) in pins.items():
            assert mel.connect_material_expressions(src,port,node,pin)
    node.set_editor_property('code', code)
    return node

def save():
    mel.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False)
    u.log('POYING_STONE '+mat.get_path_name())

mat,exists=surface('M_Court_Slate')
mat.set_editor_property('tangent_space_normal',False)
world = mel.create_material_expression(mat,u.MaterialExpressionWorldPosition,-950,-80) if not exists else None
slate=custom('Slate | silt and rain',u.CustomMaterialOutputType.CMOT_FLOAT4,-170,{'Pos':(world,'')},r"""
struct RockField
{
    float noise(float2 p)
    {
        float2 g=floor(p), f=frac(p);
        f=f*f*(3-2*f);
        float4 h=frac((dot(g,float2(1,67))+float4(0,1,67,68))*.1031);
        h*=h+33.33;
        h=frac((h+h)*h);
        return lerp(lerp(h.x,h.y,f.x),lerp(h.z,h.w,f.x),f.y);
    }
};
RockField field;
float2 p=Pos.xy;
float2 q=float2(p.x*.92+p.y*.38,p.y*.92-p.x*.38);
float rock = .53*field.noise(q*.047)+.31*field.noise(p*.133)+.16*field.noise(p*.51);
float grit = field.noise(q*.88);
float broad = .56*field.noise(p*.006)+.27*field.noise(q*.019)+.17*rock;
float2 slab=(q+(rock-.5)*2.6+(grit-.5)*.77)/float2(69,109);
slab.y+=floor(slab.x)*.5;
float2 d=abs(frac(slab)-.5);
float border=min((.5-d.x)*69,(.5-d.y)*109);
float gap=smoothstep(.15,1.45,border+(grit-.46)*.64);
float tile=field.noise(floor(slab)*7.77);
float pores=field.noise(p*.285);
float puddle=1-smoothstep(.382,.475,broad+.046*tile+.06*pores);
float albedo=(.38+.64*rock+.27*grit+.52*tile)*(.32+.68*gap)*(.55+broad);
float3 stone=lerp(float3(.086,.103,.13),float3(.163,.138,.122),smoothstep(.39,.78,broad+rock*.2));
stone*=albedo*(1-puddle*.55);
return float4(stone, lerp(.43+.27*rock,.17+.06*grit,puddle));
""")
normal=custom('Slate | eroded surface',u.CustomMaterialOutputType.CMOT_FLOAT3,205,
              {'Pos':(world,''),'Field':(slate,'')},r"""
float h=Field.r*2.4+Field.a*.32;
float2 a=ddx(Pos.xy),b=ddy(Pos.xy);
float det=a.x*b.y-a.y*b.x;
float2 slope=(float2(b.y,-b.x)*ddx(h)+float2(-a.y,a.x)*ddy(h))/max(.001,abs(det))*sign(det);
return normalize(float3(-clamp(slope,-.39,.39)*smoothstep(.15,.5,Field.a),1));
""")
if not exists:
    assert mel.connect_material_property(normal,'',u.MaterialProperty.MP_NORMAL)
    for y,prop in [(-260,u.MaterialProperty.MP_BASE_COLOR),(-30,u.MaterialProperty.MP_ROUGHNESS)]:
        mask=mel.create_material_expression(mat,u.MaterialExpressionComponentMask,-210,y)
        assert mel.connect_material_expressions(slate,'',mask,'')
        for key in 'rgba':
            mask.set_editor_property(key,(key=='a')==(y==-30))
        assert mel.connect_material_property(mask,'',prop)
save()

mat,exists=surface('M_Court_Masonry')
mat.set_editor_property('two_sided',True)
if not exists:
    vc=mel.create_material_expression(mat,u.MaterialExpressionVertexColor,-940,-60)
    assert mel.connect_material_property(vc,'',u.MaterialProperty.MP_BASE_COLOR)
else:
    vc=None
glow=custom('Ember | accent',u.CustomMaterialOutputType.CMOT_FLOAT3,155,{'Pigment':(vc,''),'Heat':(vc,'A')},
            'return Pigment*Heat*Heat*8;')
if not exists:
    assert mel.connect_material_property(glow,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
save()
