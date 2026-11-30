"""Author original centimeter-scale rigid weapons (two models per type) and Gunsmith attachment parts, and import them through Unreal.
Set CROSSHAIR_WEAPON_MODELS=Pistol,DSR50,Attachments (comma separated) to import only those; reimporting resets material slots
(setup_weapon_variants.py reapplies the finishes).
No downloaded or third-party artwork. Run with UnrealEditor-Cmd -run=pythonscript.
Generated OBJ sources are retained in ContentSource/Weapons for editing/reimport.
"""
from pathlib import Path
import math
import os
import unreal as ue
ROOT = Path(ue.Paths.project_dir())
DEST = '/Game/Crosshair/Weapons/Models'


def sub(a,b): return tuple(x-y for x,y in zip(a,b))
def cross(a,b): return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def unit(a):
    length=math.sqrt(sum(x*x for x in a))
    return tuple(x/length for x in a) if length else (0,0,1)


class Model:
    def __init__(self): self.parts=[]
    def part(self, verts, faces, mat, smooth=False): self.parts.append((verts,faces,mat,smooth))
    def profile(self, outline, width, mat=0, bevel=.12, y=0):
        # Chamfer every outline edge rather than using a cube silhouette.
        cx=sum(p[0] for p in outline)/len(outline); cz=sum(p[1] for p in outline)/len(outline)
        radius=max(.5,max(math.hypot(x-cx,z-cz) for x,z in outline))
        verts=[]
        for yy,scale in [(-width/2,1-bevel/radius),(-width/2+bevel,1),(width/2-bevel,1),(width/2,1-bevel/radius)]:
            verts.extend((cx+(x-cx)*scale,yy+y,cz+(z-cz)*scale) for x,z in outline)
        n=len(outline); faces=[tuple(reversed(range(n))),tuple(range(3*n,4*n))]
        for k in range(3):
            for i in range(n): j=(i+1)%n; faces.append((k*n+i,k*n+j,(k+1)*n+j,(k+1)*n+i))
        self.part(verts,[tuple(reversed(f)) for f in faces],mat)
    def box(self, center, size, mat=1, bevel=.08):
        x,y,z=center; a,b,c=(v/2 for v in size)
        self.profile([(x-a,z-c+bevel),(x-a+bevel,z-c),(x+a-bevel,z-c),(x+a,z-c+bevel),(x+a,z+c-bevel),(x+a-bevel,z+c),(x-a+bevel,z+c),(x-a,z+c-bevel)],b*2,mat,bevel,y)
    def tube(self, a,b,r,mat=1,r2=None,segments=32):
        axis=unit(sub(b,a)); v=unit(cross(axis,(0,0,1) if abs(axis[2])<.9 else (0,1,0))); w=cross(axis,v)
        r2=r if r2 is None else r2
        verts=[]
        for p,radius in [(a,r),(b,r2)]:
            for i in range(segments):
                angle=2*math.pi*i/segments
                verts.append(tuple(p[k]+radius*(v[k]*math.cos(angle)+w[k]*math.sin(angle)) for k in range(3)))
        faces=[tuple(reversed(range(segments))),tuple(range(segments,segments*2))]
        faces.extend((i,(i+1)%segments,(i+1)%segments+segments,i+segments) for i in range(segments))
        self.part(verts,faces,mat,True)
    def loft(self, sections, mat=0, segments=32):
        # Elliptical cross sections create a rounded stock/receiver with tapered
        # proportions. End bevels prevent the hard cuboid ends of the prototype.
        first,last=sections[0],sections[-1]
        sections=[(first[0]-.12,first[1]*.94,first[2]*.94,first[3])]+sections+[(last[0]+.12,last[1]*.94,last[2]*.94,last[3])]
        verts=[]
        for x,ry,rz,z in sections:
            verts.extend((x,ry*math.cos(i*math.tau/segments),z+rz*math.sin(i*math.tau/segments)) for i in range(segments))
        faces=[tuple(reversed(range(segments))),tuple(range((len(sections)-1)*segments,len(sections)*segments))]
        for k in range(len(sections)-1):
            for i in range(segments):
                j=(i+1)%segments; faces.append((k*segments+i,k*segments+j,(k+1)*segments+j,(k+1)*segments+i))
        self.part(verts,faces,mat,True)
    def ring(self,x,y,z,r,thickness,depth,mat=1,segments=40):
        verts=[]
        for xx,rr in [(x-depth/2,r),(x+depth/2,r),(x-depth/2,r-thickness),(x+depth/2,r-thickness)]:
            verts.extend((xx,y+rr*math.cos(i*math.tau/segments),z+rr*math.sin(i*math.tau/segments)) for i in range(segments))
        faces=[]
        for i in range(segments):
            j=(i+1)%segments
            faces.extend([(i,j,segments+j,segments+i),(2*segments+j,2*segments+i,3*segments+i,3*segments+j),(j,i,2*segments+i,2*segments+j),(segments+i,segments+j,3*segments+j,3*segments+i)])
        self.part(verts,faces,mat,True)
    def rail(self,start,end,z,width=2):
        self.box(((start+end)/2,0,z),(end-start,width,.5),1)
        for i in range(int((end-start)/.8)):
            self.box((start+i*.8,0,z+.35),(.35,width+.3,.35),1,.035)
    def grip(self):
        self.profile([(-4,2),(-1,3),(3,1),(1,-9),(-2,-10),(-5,-8)],3.2,2,.2)
        for i in range(5): self.box((-2,-1.63,-2-i*1.2),(3.4,.18,.35),2,.06)
        # Open trigger guard and curved trigger, never a solid box.
        points=[(2,0,2),(8,0,2),(9,0,-2),(6,0,-4),(2,0,-3),(2,0,2)]
        for a,b in zip(points,points[1:]): self.tube(a,b,.28,1,segments=12)
        self.tube((5,0,2),(4.7,0,-1),.22,1,segments=12)
        self.tube((4.7,0,-1),(5.5,0,-1.7),.22,1,segments=12)
    def screws(self,x,z):
        for y in [-1,1]:
            self.tube((x,y*2.2,z),(x,y*2.45,z),.32,1,segments=16)
            self.box((x,y*2.48,z),(.38,.06,.07),2,.025)
    def write(self,path):
        lines=['# Original Crosshair weapon, centimeters, X forward / Z up','mtllib Crosshair.mtl']
        index=0; normal_index=0; uv_index=0
        for mat in range(4):
            lines.append('usemtl '+['Paint','Metal','Rubber','Glass'][mat])
            for verts,faces,slot,smooth in self.parts:
                if slot!=mat: continue
                lines.extend('v %.6f %.6f %.6f'%v for v in verts)
                side_normals={}
                if smooth:
                    for face in faces[2:]:
                        normal=unit(cross(sub(verts[face[1]],verts[face[0]]),sub(verts[face[2]],verts[face[0]])))
                        for i in face: side_normals[i]=tuple(a+b for a,b in zip(side_normals.get(i,(0,0,0)),normal))
                for fi,face in enumerate(faces):
                    normal=unit(cross(sub(verts[face[1]],verts[face[0]]),sub(verts[face[2]],verts[face[0]])))
                    refs=[]
                    # Project each face into its plane to prevent degenerate cap/screw UVs.
                    drop=max(range(3),key=lambda k:abs(normal[k])); axes=[k for k in range(3) if k!=drop]
                    for i in face:
                        lines.append('vt %.6f %.6f'%(verts[i][axes[0]]/12,verts[i][axes[1]]/12)); uv_index+=1
                        n=unit(side_normals[i]) if smooth and fi>=2 else normal
                        lines.append('vn %.6f %.6f %.6f'%n); normal_index+=1
                        refs.append('%d/%d/%d'%(index+i+1,uv_index,normal_index))
                    lines.append('f '+' '.join(refs))
                index+=len(verts)
        path.write_text('\n'.join(lines)+'\n')


def automatic(smg=False):
    m=Model(); m.grip()
    # Rounded upper receiver and tapered, chamfered lower receiver.
    if smg:
        m.tube((-6,0,7),(19,0,7),2.2,0)
        m.profile([(-7,3),(12,3),(18,5),(18,7),(-7,7)],3.6,0,.16)
        m.tube((18,0,7),(31,0,7),.75,1)
        m.tube((30,0,7),(34,0,7),1.3,1,1.1)
        m.profile([(15,4),(25,4.5),(27,6),(26,8.5),(15,9)],4.4,0,.25)
        for i in range(8): m.box((16+i*1.2,0,5),( .35,4.5,1.1),2,.08)
        # Compact stock with curved butt and two metal slide rails.
        m.tube((-25,-1.3,7),(-6,-1.3,7),.35,1)
        m.tube((-25,1.3,7),(-6,1.3,7),.35,1)
        m.profile([(-28,-2),(-25,-2),(-22,6),(-23,9),(-27,10),(-29,7)],4.3,2,.24)
        m.profile([(9,3),(13,3),(14,-4),(17,-14),(14,-15),(10,-6)],2.6,1,.16)
        for y in [-1.35,1.35]:
            for i in range(3): m.box((11+i*.55,y,-5),( .15,.1,10),2,.02)
        rear=-3; front=28
    else:
        m.loft([(-8,2.15,2.3,7.3),(13,2.15,2.3,7.3),(17,1.7,1.8,7.3)],0,24)
        m.profile([(-6,2),(5,2),(9,0),(14,0),(17,5),(-7,5)],3.8,0,.2)
        m.tube((16,0,8),(46,0,8),.8,1)
        m.tube((44,0,8),(48,0,8),1.15,1,1)
        m.profile([(17,5),(33,5.5),(35,7),(34,10),(17,10)],4.5,0,.22)
        m.rail(17,34,10.3)
        for y in [-2.3,2.3]:
            for i in range(7): m.box((19+i*1.85,y,7.7),(1.1,.15,.65),2,.12)
        m.tube((-26,0,7),(-8,0,7),1.1,1)
        m.loft([(-27,2,1.25,7.8),(-24,2.15,1.3,7.8),(-13,1.7,1.15,7.8)],0)
        m.profile([(-27,-2),(-25,-2),(-13,5.8),(-13,7.5),(-16,7.5),(-27,.5)],2.2,0,.2)
        m.profile([(-29,-2),(-27,-2),(-27,8),(-29,8)],4.6,2,.15)
        m.profile([(9,1),(15,1),(15,-7),(19,-13),(17,-15),(12,-14),(9,-7)],3.1,1,.18)
        for y in [-1.59,1.59]:
            for i in range(4): m.box((10+i*.8,y,-6),( .22,.12,9),2,.025)
        rear=-4; front=38
    # Ejection port, charging handle, safety selector, pins, sight aperture.
    m.box((8,2.27,7.5),(6,.13,1.7),2,.1)
    m.box((9,2.4,6.7),(5,.2,.18),1,.04)
    m.tube((-4,-2.2,7),(-4,-3.4,7),.35,1)
    m.tube((-4,-3.4,7),(-1,-3.4,7),.3,1)
    m.screws(-3,4); m.screws(13,4)
    m.rail(-6,13,10.2)
    m.box((rear,0,11),(1.8,2.3,1.3),1)
    m.ring(rear,0,12.8,.75,.16,.35)
    m.box((front,0,10),(1.2,2,3.8),1)
    m.box((front,0,12.65),(.5,.2,.7),1,.025)
    for y in [-.8,.8]: m.box((front,y,12.2),(.7,.15,1.3),1,.05)
    # Military field fittings: recessed-looking handguard slots, sling mounts,
    # magazine floorplate and a bored muzzle device instead of a solid barrel cap.
    end=34 if smg else 48
    m.ring(end,0,7 if smg else 8,1.28,.38,2.5)
    for side in [-1,1]:
        for i in range(4):
            m.box((17+i*2.5,side*(2.24 if smg else 2.29),8.5),(1.65,.16,.48),2,.14)
        m.tube((-19,side*2,6),(-19,side*3,6),.24,1,segments=16)
        m.tube((22,side*2,5),(22,side*3,5),.22,1,segments=16)
    m.box((15,0,-14.7),(5,3.25,.65),2,.15)
    return m


def sniper():
    m=Model(); m.grip()
    m.loft([(-35,2.3,4.5,2),(-31,2.5,4.5,2),(-23,2.1,3.8,3),(-12,1.7,2.1,4.8),(-7,1.9,1.8,5)],0)
    m.loft([(-7,2,1.7,5),(20,2.15,1.7,5),(31,1.9,1.4,5),(35,1.5,1.1,5)],0)
    m.profile([(-36,-3),(-34,-3),(-34,7),(-36,7)],5.6,2,.18)
    m.loft([(-29,1.9,1.1,9),(-26,2.15,1.4,9),(-17,2.15,1.4,9),(-13,1.8,1.1,9)],0)
    m.tube((-8,0,8),(24,0,8),2,1,1.6)
    m.tube((24,0,8),(72,0,8),1.25,1,.8)
    m.ring(70,0,8,1.1,.4,2)
    m.profile([(8,3),(14,3),(14,-3),(8,-3)],3.5,1,.12)
    m.tube((0,2,8),(0,5,6),.4,1)
    m.tube((0,5,6),(0,5,4),.55,1,.75)
    m.screws(-5,5); m.screws(24,5)
    m.rail(-9,15,10)
    # The scope is a Gunsmith part (SM_Att_Scope on the rail). Low iron sights for when it is swapped off:
    # rear aperture on the rail and a front post near the muzzle, sight line at z=12.3.
    m.box((-7,0,10.9),(1.6,2.2,1.0),1)
    m.ring(-7,0,12.3,.7,.16,.35)
    m.box((66,0,9.6),(1,1.6,2.2),1)
    m.box((66,0,11.6),(.35,.2,1.4),1,.03)
    for i in range(10): m.box((26+i*.65,2.68,5),( .25,.12,.8),2,.025)
    # Tactical precision-rifle fittings: cheek-rest hardware, bipod and muzzle brake.
    for y in [-1.7,1.7]:
        m.tube((-24,y,6),(-24,y,9),.25,1,segments=16)
        m.tube((29,y,4),(48,y,3),.4,1,segments=24)
        m.box((47,y,2.8),(3,1.2,.7),2,.14)
    m.ring(72,0,8,1.5,.65,4)
    for x in [71,72.5]:
        for y in [-1.48,1.48]: m.box((x,y,8),(.6,.15,.6),2,.08)
    m.box((11,0,-3.3),(6,3.8,.6),2,.12)
    return m

def pistol():
    m=Model(); m.grip()
    # Slide with cocking serrations, exposed barrel crown, frame and hammer.
    m.profile([(-6,3.2),(14,3.2),(15,4),(15,7.2),(14,8),(-5,8),(-6,7)],2.9,0,.18)
    m.profile([(-5,1.8),(12,1.8),(13,3.4),(-6,3.4)],2.6,0,.14)
    for side in [-1,1]:
        for i in range(7): m.box((-4.5+i*.7,side*1.52,5.6),(.28,.14,3),2,.03)
    m.tube((14,0,5.7),(17,0,5.7),.75,1)
    m.ring(17,0,5.7,.85,.25,.8)
    m.box((3,1.46,7),(4,.12,1.5),2,.05)
    m.box((-6.5,0,6.5),(1,1,1.6),1,.08)
    # Notched rear sight and post front sight share a line at z=8.9.
    for y in [-.6,.6]: m.box((-4,y,8.5),(1.2,.7,.9),1,.05)
    m.box((13,0,8.45),(.8,.5,.9),1,.05)
    m.box((-1.5,0,-10.3),(4,3,.6),2,.1)
    m.screws(-3,2.6)
    return m


# Second model of each weapon type. Original shapes built from the same primitives; sight lines are noted
# because the Gunsmith centres them (IronSightHeight in setup_weapon_variants.py).

def bullpup_sniper():
    """DSR-50: bullpup precision rifle, magazine behind the grip, long fluted barrel and a large brake. Irons at z=12.6."""
    m=Model(); m.grip()
    m.profile([(-34,-4),(-30,-4),(-26,2),(-6,2),(-2,4),(20,4),(22,6),(22,10),(-30,10),(-34,8)],4.4,0,.22)
    m.profile([(-36,-5),(-34,-5),(-34,9),(-36,9)],4.8,2,.18)
    m.box((-28,0,11),(7,3,1.4),2,.2)
    m.profile([(-16,2),(-9,2),(-9,-6),(-16,-6)],3.2,1,.14)
    m.box((-12.5,0,-6.3),(7.4,3.4,.6),2,.1)
    m.tube((20,0,8),(70,0,8),1.15,1,.85)
    for i in range(6): m.box((26+i*5,0,9.05),(3.2,.5,.12),2,.04)
    m.tube((68,0,8),(73,0,8),1.5,1)
    m.ring(70.5,0,8,1.65,.55,4.5)
    for x in [69.5,71.5]:
        for y in [-1.6,1.6]: m.box((x,y,8),(.7,.15,.7),2,.08)
    m.rail(-26,18,10.3)
    m.tube((-20,2.2,7),(-20,4.4,6),.4,1)
    m.tube((-20,4.4,6),(-20,4.4,4.5),.6,1,.8)
    for y in [-1.6,1.6]: m.tube((24,y,4.2),(44,y,3.2),.4,1,segments=24)
    m.screws(-22,5); m.screws(10,6)
    m.box((-24,0,11.4),(1.6,2.2,1.0),1)
    m.ring(-24,0,12.6,.7,.16,.35)
    m.box((64,0,9.7),(1,1.6,2.4),1)
    m.box((64,0,11.9),(.35,.2,1.4),1,.03)
    return m


def kalashnikov():
    """AK-47: stamped receiver, wooden furniture (painted slot, so camos apply), curved magazine. Irons at z=12.0."""
    m=Model(); m.grip()
    m.profile([(-6,2),(16,2),(18,4),(18,9),(-6,9.5),(-7,6)],3.6,1,.16)
    m.tube((-6,0,8.6),(15,0,8.6),1.75,1,1.6)
    m.profile([(18,4),(34,4.6),(36,6),(36,9),(18,9.5)],4.0,0,.3)
    m.tube((18,0,10.4),(36,0,10.4),.95,0,.9)
    m.tube((36,0,10.4),(40,0,10.4),.55,1)
    m.tube((36,0,7),(52,0,7),.75,1)
    m.box((48,0,8.6),(1.6,1.6,3.2),1)
    m.box((48,0,11.4),(.3,.2,1.2),1,.03)
    for y in [-.7,.7]: m.box((48,y,11.3),(.6,.15,1.4),1,.04)
    m.ring(52,0,7,1.0,.35,2.4)
    m.box((19,0,11.0),(3,2.2,.8),1)
    for y in [-.6,.6]: m.box((19,y,11.8),(.8,.5,.9),1,.04)
    m.profile([(9,2),(14,2),(15,-4),(18,-12),(19,-17),(15,-18),(12,-12),(10,-5)],3.0,1,.16)
    for i in range(4): m.box((12+i*1.2,0,-5-i*2.6),(1.6,3.15,.25),2,.05)
    m.profile([(-30,-3),(-27,-3),(-6,5),(-6,9),(-10,9.5),(-30,3)],3.2,0,.3)
    m.profile([(-31,-3.5),(-29.5,-3.5),(-29.5,3.5),(-31,3.5)],3.6,1,.12)
    m.tube((12,2.1,8),(12,3.6,8),.45,1)
    m.box((3,2.0,6.5),(8,.15,.8),1,.05)
    m.rail(-2,10,10.4)
    m.screws(-3,4); m.screws(14,4)
    for side in [-1,1]: m.tube((-20,side*1.6,1),(-20,side*2.4,1),.22,1,segments=16)
    return m


def boxy_smg():
    """UMP45: boxy polymer SMG, straight magazine, folding skeleton stock. Irons at z=13.0."""
    m=Model(); m.grip()
    m.profile([(-6,2),(20,2),(22,4),(22,10.5),(-6,10.5),(-7,7)],4.4,0,.2)
    for i in range(5): m.box((10+i*2,2.23,7),(1.2,.12,2.2),2,.1)
    m.rail(-4,16,10.8)
    m.tube((22,0,7.5),(28,0,7.5),.8,1)
    m.ring(28,0,7.5,1.1,.35,2)
    m.profile([(9,2),(15,2),(16,-4),(18,-13),(13,-13),(11,-4)],3.0,1,.16)
    m.box((15.5,0,-13.3),(5.4,3.3,.6),2,.12)
    m.tube((-6,0,8),(-24,0,8),.6,0)
    m.tube((-6,0,3),(-24,0,1),.6,0)
    m.profile([(-27,-1),(-24,-1),(-24,10),(-27,10)],3.6,2,.2)
    m.box((14,2.5,9),(3,.4,.8),1,.05)
    m.box((-3,0,11.8),(1.6,2.2,1.2),1)
    m.ring(-3,0,13.0,.7,.16,.35)
    m.box((19,0,12.0),(1.2,2.0,1.6),1)
    m.box((19,0,12.8),(.3,.2,.8),1,.03)
    m.screws(-2,4); m.screws(17,4)
    return m


def magnum_pistol():
    """Desert Eagle: heavy slide with a full-length top groove and a large trigger guard. Sights at z=11.2."""
    m=Model(); m.grip()
    m.profile([(-7,3.5),(18,3.5),(19,4.5),(19,9),(18,9.8),(-6,9.8),(-7,8.5)],3.2,0,.18)
    m.profile([(-5,2),(16,2),(17,3.6),(-6,3.6)],2.8,0,.14)
    for side in [-1,1]:
        for i in range(6): m.box((-5+i*.75,side*1.62,6.8),(.3,.14,3.6),2,.03)
    m.box((6,0,10.0),(22,1.2,.4),1,.05)
    m.tube((16,0,6.5),(19.3,0,6.5),.6,1)
    m.ring(19.2,0,6.5,.9,.35,.6)
    m.box((-7.5,0,8.5),(1.2,1.1,1.8),1,.08)
    for y in [-.6,.6]: m.box((-5,y,10.6),(1.2,.7,1.2),1,.05)
    m.box((17,0,10.5),(.8,.5,1.4),1,.05)
    m.box((-1.5,0,-10.3),(4,3.2,.7),2,.1)
    m.screws(-3,2.6); m.screws(12,2.8)
    return m


# Gunsmith parts. Each is modelled in its mount's space: X forward, Z up, origin on the mount point
# (rail top, muzzle face, fore-end underside, magazine well, stock butt). Sight lines: scope 4.5, red dot 3.4.

def part_scope():
    m=Model()
    for x in [-7,7]:
        m.box((x,0,1.0),(2,3.5,2.0),1)
        m.ring(x,0,4.5,1.65,.25,1.4)
    m.tube((-17,0,4.5),(12,0,4.5),1.4,1)
    m.tube((12,0,4.5),(20,0,4.5),1.4,1,2.5)
    m.ring(20,0,4.5,2.65,.3,1.1)
    m.tube((20.1,0,4.5),(20.2,0,4.5),2.3,3)
    m.tube((-17,0,4.5),(-22,0,4.5),1.4,1,1.9)
    m.tube((-22.15,0,4.5),(-22.1,0,4.5),1.65,3)
    m.ring(-22,0,4.5,2,.35,1.2)
    for x in [-20,-18,15,17]: m.ring(x,0,4.5,1.85 if x<0 else 2.25,.12,.3,2)
    m.tube((-1,0,5.5),(-1,0,7.5),1.05,1)
    m.tube((-1,1,4.5),(-1,3,4.5),1,1)
    return m

def part_red_dot():
    m=Model()
    m.box((0,0,.4),(5,2.6,.8),1)
    for y in [-1.25,1.25]: m.box((.6,y,2.6),(2.4,.4,3.6),1,.06)
    m.box((.6,0,4.5),(2.4,2.9,.5),1,.06)
    # Open window: the HUD draws the dot, so nothing blocks the view through the sight.
    for z in [.95,4.15]: m.box((1.2,0,z),(.3,2.3,.25),3,.02)
    m.box((-1.6,0,1.5),(1.2,1.2,1.4),2,.1)
    m.tube((-.6,1.4,1.6),(-.6,1.9,1.6),.45,1,segments=16)
    return m

def part_suppressor():
    m=Model()
    m.tube((-.5,0,0),(16,0,0),1.7,1)
    m.ring(16,0,0,1.75,.5,.8)
    for x in [3,13]: m.ring(x,0,0,1.8,.15,.4,2)
    return m

def part_muzzle_brake():
    m=Model()
    m.tube((-.3,0,0),(4.5,0,0),1.3,1)
    m.ring(4.5,0,0,1.35,.5,.8)
    for x in [1.2,2.6]:
        for y in [-1.3,1.3]: m.box((x,y,0),(.7,.12,.8),2,.06)
    return m

def part_long_barrel():
    m=Model()
    m.tube((-.3,0,0),(8,0,0),.85,1,.8)
    m.ring(8,0,0,1.05,.3,1.2)
    return m

def part_extended_mag():
    m=Model()
    m.profile([(-3.3,.5),(3.3,.5),(4.3,-10),(6.3,-19),(1,-21.5),(-2.2,-11)],3.4,1,.16)
    m.box((3.8,0,-21.2),(6.2,3.8,.8),2,.12)
    for i in range(3): m.box((1+i*1.1,0,-6-i*4),(2.4,3.55,.25),2,.05)
    return m

def part_dual_mag():
    m=Model()
    for y in [0,3.7]:
        m.profile([(-3.1,.5),(3.1,.5),(3.8,-6),(5.4,-14),(.6,-15.5),(-2.1,-7)],3.2,1,.16,y)
        m.box((3,y,-15.3),(5.4,3.5,.7),2,.12)
    for z in [-4,-9]: m.box((.8+(-z)*.12,1.85,z),(5.4,7.4,1.3),2,.25)
    return m

def part_foregrip():
    m=Model()
    m.box((0,0,-.5),(4,2.6,1.0),1)
    m.tube((0,0,-.8),(.6,0,-8.5),1.25,2,1.15)
    for i in range(4):
        for y in [-1.22,1.22]: m.box((.15+i*.15,y,-2.5-i*1.5),(1.6,.12,.35),2,.04)
    m.tube((.6,0,-8.5),(.62,0,-8.9),1.3,1)
    return m

def part_laser():
    m=Model()
    m.box((0,0,-.4),(3.6,2.2,.8),1)
    m.box((.4,0,-1.9),(5.2,2.4,2.4),1,.2)
    m.tube((3,.5,-1.9),(3.2,.5,-1.9),.45,3,segments=16)
    m.tube((3,-.6,-1.9),(3.2,-.6,-1.9),.3,3,segments=16)
    m.box((-1.4,1.25,-1.9),(1.2,.3,.8),2,.08)
    return m

def part_light_stock():
    m=Model()
    for y in [-1.1,1.1]: m.tube((.5,y,1.5),(-6,y,1.5),.35,1,segments=16)
    m.tube((.5,0,-2.5),(-6,0,-1.5),.35,1,segments=16)
    m.box((-6.3,0,.5),(.9,3.2,10),2,.2)
    return m

def part_heavy_stock():
    m=Model()
    m.box((-1.2,0,0),(2.6,5,11.5),2,.4)
    m.box((5,0,6.2),(10,3.2,2.4),2,.5)
    for y in [-1.65,1.65]: m.tube((5,y,5),(5,y,7.2),.25,1,segments=16)
    return m

source=ROOT/'ContentSource'/'Weapons'; source.mkdir(parents=True,exist_ok=True)
(source/'Crosshair.mtl').write_text('\n'.join('newmtl '+n+'\nKd .1 .1 .1\n' for n in ['Paint','Metal','Rubber','Glass']))
tools=ue.AssetToolsHelpers.get_asset_tools(); assets=ue.EditorAssetLibrary
only=[n for n in os.environ.get('CROSSHAIR_WEAPON_MODELS','').split(',') if n]

def import_model(name,model,folder):
    obj=source/('SM_'+name+'.obj'); model.write(obj)
    options=ue.FbxImportUI(); options.set_editor_property('import_mesh',True)
    options.set_editor_property('import_materials',False); options.set_editor_property('import_textures',False)
    options.set_editor_property('automated_import_should_detect_type',False)
    options.set_editor_property('mesh_type_to_import',ue.FBXImportType.FBXIT_STATIC_MESH)
    data=options.get_editor_property('static_mesh_import_data'); data.set_editor_property('combine_meshes',True)
    data.set_editor_property('auto_generate_collision',False)
    data.set_editor_property('normal_import_method',ue.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    task=ue.AssetImportTask(); task.set_editor_property('filename',str(obj)); task.set_editor_property('destination_path',folder)
    task.set_editor_property('destination_name','SM_'+name); task.set_editor_property('automated',True)
    task.set_editor_property('replace_existing',True); task.set_editor_property('save',True); task.set_editor_property('options',options)
    tools.import_asset_tasks([task])
    mesh=assets.load_asset(folder+'/SM_'+name)
    if not mesh: raise RuntimeError('Model import failed: '+name)
    for i,slot in enumerate(mesh.get_editor_property('static_materials')): ue.log(name+' slot '+str(i)+' = '+str(slot.get_editor_property('material_slot_name')))
    return mesh

# The first model of each type. Its definition asset (DA_<name>) is created here; setup_weapon_variants.py tunes it.
for name,model in [('AR',automatic()),('SMG',automatic(True)),('Sniper',sniper()),('Pistol',pistol())]:
    if only and name not in only: continue
    mesh=import_model(name,model,DEST)
    slots=mesh.get_editor_property('static_materials')
    if len(slots)<3: raise RuntimeError('Expected paint/metal/rubber slots: '+str(slots))
    path='/Game/Crosshair/Weapons/DA_'+name
    if not assets.does_asset_exist(path) and not assets.duplicate_asset('/Game/Crosshair/Weapons/DA_SMG',path): raise RuntimeError('Could not create '+path)
    definition=assets.load_asset(path)
    definition.set_editor_property('presentation_mesh',mesh); definition.set_editor_property('use_prototype_geometry',False)
    definition.set_editor_property('display_name',{'AR':'M4A1','SMG':'MP5','Sniper':'Intervention','Pistol':'M9'}[name])
    definition.set_editor_property('hip_offset',ue.Vector(38,13,-18) if name=='Pistol' else ue.Vector(48,12,-19))
    definition.set_editor_property('aim_offset',ue.Vector(30,0,-8.9) if name=='Pistol' else ue.Vector(35,0,-15 if name=='Sniper' else -12.8))
    if name=='Pistol':
        # Semi-automatic sidearm: quick to raise, four body shots up close, weaker than every primary at range.
        for key,value in dict(automatic=False,magazine_size=12,shot_interval=.16,reload_seconds=1.4,equip_seconds=.2,aim_seconds=.14,
                              hip_spread_degrees=1.4,aim_spread_degrees=.2,recoil_degrees=.8,aim_fov=70.0,body_damage=34.0,head_damage=67.0,
                              match_max_damage=30.0,match_min_damage=20.0,match_falloff_start=1200.0,match_falloff_end=3000.0,
                              match_head_multiplier=1.5,match_limb_multiplier=1.0,left_hand_grip=ue.Vector(2,-3.5,-5)).items():
            definition.set_editor_property(key,value)
    assets.save_loaded_asset(definition,False)
    if name=='Pistol':
        character=assets.load_asset('/Game/Crosshair/Player/BP_PracticeCharacter')
        cdo=ue.get_default_object(character.generated_class())
        loadout=list(cdo.get_editor_property('default_loadout'))
        if definition not in loadout:
            loadout.append(definition); cdo.set_editor_property('default_loadout',loadout)
        if not assets.save_loaded_asset(character,False): raise RuntimeError('Could not save the character')
        ue.log('CROSSHAIR_PISTOL_LOADOUT '+str([w.get_name() for w in cdo.get_editor_property('default_loadout')]))

# Second model of each type; their definitions are made by setup_weapon_variants.py.
for name,model in [('DSR50',bullpup_sniper()),('AK47',kalashnikov()),('UMP45',boxy_smg()),('DesertEagle',magnum_pistol())]:
    if only and name not in only: continue
    import_model(name,model,DEST)

# Gunsmith parts (CrosshairWeaponCatalog::PartMesh loads them by these names).
PARTS='/Game/Crosshair/Weapons/Attachments'
for name,model in [('Scope',part_scope()),('RedDot',part_red_dot()),('Suppressor',part_suppressor()),('MuzzleBrake',part_muzzle_brake()),
                   ('LongBarrel',part_long_barrel()),('ExtendedMag',part_extended_mag()),('DualMag',part_dual_mag()),('Foregrip',part_foregrip()),
                   ('Laser',part_laser()),('LightStock',part_light_stock()),('HeavyStock',part_heavy_stock())]:
    if only and 'Att_'+name not in only and 'Attachments' not in only: continue
    import_model('Att_'+name,model,PARTS)
ue.log('CROSSHAIR_AUTHORED_MODELS_OK')
