"""Two models of every weapon type, their Gunsmith mount points, finishes and camos.

Run after create_weapon_models.py (which imports the models and Gunsmith parts):
  UnrealEditor-Cmd <project> -run=pythonscript -script=<this file> -unattended -NullRHI -nosound

First model of each type (DA_Sniper, DA_AR, DA_SMG, DA_Pistol, in the soldier's DefaultLoadout) keeps its tuned stats
and gets a name, a move speed and mounts. The second model (DA_DSR50, DA_AK47, DA_UMP45, DA_DesertEagle) starts as a
copy of the first and changes from there; the soldier Blueprint lists them in WeaponVariants.

Mount points are in model space (cm, X forward, Z up): optic = top of the rail, muzzle = muzzle face, underbarrel =
fore-end underside, magazine = where the magazine meets the gun, stock = butt. iron = iron sight line height.
"""
import unreal as ue

assets = ue.EditorAssetLibrary
WEAPONS = '/Game/Crosshair/Weapons'
MODELS = WEAPONS + '/Models'
PARTS = WEAPONS + '/Attachments'
FINISHES = WEAPONS + '/Finishes'
SLOT_FINISH = {'Paint': 'M_PaintedWeapon', 'Metal': 'M_WeaponMetal', 'Rubber': 'M_WeaponRubber', 'Glass': 'M_OpticGlass'}
CAMOS = ['Woodland', 'Desert', 'RedTiger', 'Arctic']


def vec(v):
    return ue.Vector(*v)


# name: base copy, model, display name, type, move speed, mounts, iron sight height, then changes to the copied stats.
# Changes are absolute values, or a ('x', factor) pair that scales the copied value.
DESIGNS = [
    dict(name='Sniper', mesh='SM_Sniper', display='Intervention', category=0, move=1.0,
         optic=(3, 0, 10.5), muzzle=(74, 0, 8), under=(18, 0, 3.4), mag=(11, 0, -3), mag_scale=.5, stock=(-36, 0, 2), iron=12.3),
    dict(name='DSR50', base='Sniper', mesh='SM_DSR50', display='DSR-50', category=0, move=.95,
         optic=(-4, 0, 10.9), muzzle=(73, 0, 8), under=(14, 0, 4), mag=(-12.5, 0, 0), mag_scale=.6, stock=(-36, 0, 2), iron=12.6,
         # Heavier bullpup: 4 rounds, slower bolt and reload, more zoom, deeper wallbangs.
         stats=dict(magazine_size=4, shot_interval=('x', 1.18), reload_seconds=('x', 1.2), aim_seconds=('x', 1.15),
                    recoil_degrees=('x', 1.25), hip_spread_degrees=('x', 1.15), penetration_depth=('x', 1.4),
                    match_limb_multiplier=.85, aim_fov=('x', .88), aim_offset=(35, 0, -15.4))),
    dict(name='AR', mesh='SM_AR', display='M4A1', category=1, move=.97,
         optic=(6, 0, 10.7), muzzle=(49.3, 0, 8), under=(25, 0, 5), mag=(13, 0, 1), mag_scale=1, stock=(-29, 0, 3), iron=12.8),
    dict(name='AK47', base='AR', mesh='SM_AK47', display='AK-47', category=1, move=.94,
         optic=(4, 0, 11.4), muzzle=(53.2, 0, 7), under=(28, 0, 4.3), mag=(12, 0, 2), mag_scale=1, stock=(-31, 0, 0), iron=12.0,
         # Harder hitting (3 shots at every range) but slower firing, with more kick.
         stats=dict(shot_interval=.11, match_max_damage=45.0, match_min_damage=34.0, body_damage=25.0, head_damage=50.0,
                    recoil_degrees=('x', 1.45), hip_spread_degrees=('x', 1.15), reload_seconds=('x', 1.1),
                    aim_seconds=('x', 1.1), penetration_depth=('x', 1.2), aim_offset=(35, 0, -12.0))),
    dict(name='SMG', mesh='SM_SMG', display='MP5', category=2, move=1.05,
         optic=(5, 0, 10.7), muzzle=(35.3, 0, 7), under=(20, 0, 4), mag=(11, 0, 3), mag_scale=.8, stock=(-29, 0, 4), iron=12.8),
    dict(name='UMP45', base='SMG', mesh='SM_UMP45', display='UMP45', category=2, move=1.03,
         optic=(5, 0, 11.4), muzzle=(29, 0, 7.5), under=(17, 0, 2), mag=(13.5, 0, 2), mag_scale=.85, stock=(-27, 0, 4.5), iron=13.0,
         # Slower, heavier rounds that hold damage further: 3 shots to 12 m, 4 to 30 m.
         stats=dict(magazine_size=25, shot_interval=('x', 1.25), match_max_damage=40.0, match_min_damage=25.0,
                    match_falloff_start=1200.0, match_falloff_end=3000.0, recoil_degrees=('x', 1.25),
                    reload_seconds=('x', 1.1), aim_offset=(35, 0, -13.0))),
    dict(name='Pistol', mesh='SM_Pistol', display='M9', category=3, move=1.05,
         optic=(4, 0, 8.0), muzzle=(17.4, 0, 5.7), under=(8, 0, 1.8), mag=(-1.5, 0, -10), mag_scale=.4, stock=(-7, 0, 5), iron=8.9),
    dict(name='DesertEagle', base='Pistol', mesh='SM_DesertEagle', display='Desert Eagle', category=3, move=1.0,
         optic=(5, 0, 10.2), muzzle=(19.6, 0, 6.5), under=(10, 0, 2), mag=(-1.5, 0, -10), mag_scale=.4, stock=(-8, 0, 5), iron=11.2,
         # Hand cannon: 7 rounds, 2 body shots up close, slow follow-up and heavy recoil.
         stats=dict(magazine_size=7, shot_interval=.3, reload_seconds=1.8, recoil_degrees=2.2, hip_spread_degrees=1.8,
                    aim_seconds=.18, match_max_damage=50.0, match_min_damage=34.0, match_falloff_start=1500.0,
                    match_falloff_end=3500.0, body_damage=50.0, head_damage=100.0, aim_offset=(30, 0, -11.2))),
]


def finish_mesh(mesh):
    """Every material slot gets its project finish by slot name (reimports reset them)."""
    slots = []
    for previous in mesh.get_editor_property('static_materials'):
        key = str(previous.get_editor_property('material_slot_name'))
        material = assets.load_asset(FINISHES + '/' + SLOT_FINISH.get(key, 'M_WeaponMetal'))
        if not material:
            raise RuntimeError('Missing finish for slot ' + key)
        slot = previous.copy()
        slot.set_editor_property('material_interface', material)
        slots.append(slot)
    mesh.set_editor_property('static_materials', slots)
    if not assets.save_loaded_asset(mesh, False):
        raise RuntimeError('Could not save ' + mesh.get_path_name())
    return slots


def camos(slots):
    """The four camos recolour the painted surfaces only, like the original weapons."""
    skins = []
    for name in CAMOS:
        instance = assets.load_asset(FINISHES + '/MI_' + name)
        if not instance:
            raise RuntimeError('Missing camo MI_' + name)
        skin = ue.CrosshairWeaponSkin()
        skin.set_editor_property('id', name)
        skin.set_editor_property('display_name', 'Red Tiger' if name == 'RedTiger' else name)
        skin.set_editor_property('materials', [instance if str(s.get_editor_property('material_slot_name')) == 'Paint' else None for s in slots])
        skins.append(skin)
    return skins


definitions = {}
for design in DESIGNS:
    path = WEAPONS + '/DA_' + design['name']
    if not assets.does_asset_exist(path):
        if 'base' not in design:
            raise RuntimeError('Missing ' + path + ' (run create_crosshair_assets.py / create_weapon_models.py first)')
        if not assets.duplicate_asset(WEAPONS + '/DA_' + design['base'], path):
            raise RuntimeError('Could not create ' + path)
        fresh = True
    else:
        fresh = False
    weapon = assets.load_asset(path)
    mesh = assets.load_asset(MODELS + '/' + design['mesh'])
    if not mesh:
        raise RuntimeError('Missing model ' + design['mesh'] + ' (run create_weapon_models.py first)')
    slots = finish_mesh(mesh)
    weapon.set_editor_property('presentation_mesh', mesh)
    weapon.set_editor_property('use_prototype_geometry', False)
    weapon.set_editor_property('display_name', design['display'])
    weapon.set_editor_property('category', design['category'])
    weapon.set_editor_property('move_speed_multiplier', design['move'])
    weapon.set_editor_property('optic_mount', vec(design['optic']))
    weapon.set_editor_property('muzzle_mount', vec(design['muzzle']))
    weapon.set_editor_property('underbarrel_mount', vec(design['under']))
    weapon.set_editor_property('magazine_mount', vec(design['mag']))
    weapon.set_editor_property('magazine_scale', design['mag_scale'])
    weapon.set_editor_property('stock_mount', vec(design['stock']))
    weapon.set_editor_property('iron_sight_height', design['iron'])
    weapon.set_editor_property('skins', camos(slots))
    if 'base' in design:
        # Stats always start again from the first model, so rerunning never compounds the scaling.
        base = assets.load_asset(WEAPONS + '/DA_' + design['base'])
        for key, value in design['stats'].items():
            if isinstance(value, tuple) and value and value[0] == 'x':
                copied = base.get_editor_property(key)
                value = int(round(copied * value[1])) if isinstance(copied, int) else copied * value[1]
            elif key in ('aim_offset',):
                value = vec(value)
            weapon.set_editor_property(key, value)
        # Values not listed stay as the first model's.
        for key in ('automatic', 'aim_style', 'hip_offset', 'mesh', 'fire_sound', 'equip_seconds', 'stow_seconds', 'draw_seconds',
                    'range', 'aim_spread_degrees', 'penetration_layers', 'penetration_damage_scale', 'match_head_multiplier',
                    'left_hand_grip'):
            if key not in design['stats']:
                weapon.set_editor_property(key, base.get_editor_property(key))
        for key in ('match_falloff_start', 'match_falloff_end', 'match_min_damage', 'match_max_damage', 'match_limb_multiplier',
                    'magazine_size', 'shot_interval', 'reload_seconds', 'aim_seconds', 'recoil_degrees', 'hip_spread_degrees',
                    'penetration_depth', 'aim_fov', 'body_damage', 'head_damage', 'aim_offset'):
            if key not in design['stats']:
                weapon.set_editor_property(key, base.get_editor_property(key))
    if not assets.save_loaded_asset(weapon, False):
        raise RuntimeError('Could not save ' + path)
    definitions[design['name']] = weapon
    ue.log('CROSSHAIR_WEAPON %s "%s" type=%d move=%.2f mag=%d interval=%.3f damage=%.0f-%.0f%s' % (
        design['name'], design['display'], design['category'], design['move'], weapon.get_editor_property('magazine_size'),
        weapon.get_editor_property('shot_interval'), weapon.get_editor_property('match_max_damage'),
        weapon.get_editor_property('match_min_damage'), ' (new)' if fresh else ''))

for part in ['Scope', 'RedDot', 'Suppressor', 'MuzzleBrake', 'LongBarrel', 'ExtendedMag', 'DualMag', 'Foregrip', 'Laser', 'LightStock', 'HeavyStock']:
    mesh = assets.load_asset(PARTS + '/SM_Att_' + part)
    if not mesh:
        raise RuntimeError('Missing Gunsmith part SM_Att_' + part)
    finish_mesh(mesh)

character = assets.load_asset('/Game/Crosshair/Player/BP_PracticeCharacter')
cdo = ue.get_default_object(character.generated_class())
loadout = [w.get_name() for w in cdo.get_editor_property('default_loadout')]
if loadout != ['DA_Sniper', 'DA_AR', 'DA_SMG', 'DA_Pistol']:
    raise RuntimeError('Unexpected DefaultLoadout ' + str(loadout))
cdo.set_editor_property('weapon_variants', [definitions[n] for n in ['DSR50', 'AK47', 'UMP45', 'DesertEagle']])
if not assets.save_loaded_asset(character, False):
    raise RuntimeError('Could not save the soldier Blueprint')
ue.log('CROSSHAIR_WEAPON_VARIANTS ' + str([w.get_name() for w in cdo.get_editor_property('weapon_variants')]))
ue.log('CROSSHAIR_WEAPON_VARIANTS_OK')
