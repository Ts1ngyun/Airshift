"""Interpolation in Unreal world centimetres, with no runtime package dependency.

  from AirshiftTerrain import load
  terrain = load('iceland')  # or 'spacecenter'
  z_cm = terrain.height(x_cm, y_cm)

X increases with column and Y with row in all supplied rasters. Coordinates
are those in the user's level, before any tactical UI compass rotation.
Values reference the landscape surface, so a bridge deck or roof can be higher.
"""
import json
import math
import copy
from pathlib import Path
from array import array
import sys
from functools import lru_cache

HERE=Path(__file__).resolve().parent

class Grid:
    def __init__(self,base,info):
        self.info=info
        self.x0=info['origin_x_cm']
        self.y0=info['origin_y_cm']
        self.step=100*info['step_m']
        self.w=info['width'];self.h=info['height']
        self.x1=self.x0+self.step*(self.w-1)
        self.y1=self.y0+self.step*(self.h-1)
        self.values=array('H')
        with (base/info['raw_path']).open('rb') as file:
            self.values.fromfile(file,self.w*self.h)
            if file.read(1):raise ValueError('Unexpected trailing raster data')
        if sys.byteorder!='little':self.values.byteswap()
    def contains(self,x,y):
        return self.x0<=x<=self.x1 and self.y0<=y<=self.y1
    def sample(self,x,y,triangular=False):
        # Inclusive boundary vertices. No extrapolation.
        u=(x-self.x0)/self.step;v=(y-self.y0)/self.step
        i=min(int(u),self.w-2);j=min(int(v),self.h-2)
        u-=i;v-=j
        t=j*self.w+i;b=t+self.w
        a=self.values
        if triangular:
            if u>=v:return a[t]*(1-u)+a[t+1]*(u-v)+a[b+1]*v
            return a[t]*(1-v)+a[b]*(v-u)+a[b+1]*u
        return (a[t]*(1-u)+a[t+1]*u)*(1-v)+(a[b]*(1-u)+a[b+1]*u)*v

class Terrain:
    def __init__(self,key,directory=None):
        if key not in ('iceland','spacecenter'):raise ValueError('Choose iceland or spacecenter')
        self.key=key
        self.base=(HERE/'maps' if directory is None else Path(directory))/key
        self.meta=json.loads((self.base/'field.json').read_text())
        self.center_cm=tuple(self.meta['center_cm'])
        self.extent_cm=tuple(self.meta['extent_cm'])
        self.origin_xy_cm=self.center_cm[:2]
        self.limits_cm=tuple(round(v*100) for v in self.meta['xy_limits_m'])
        self.fine=Grid(self.base,self.meta['fields']['fine'])
        self.coarse=Grid(self.base,self.meta['fields']['coarse'])
        self.unit_cm=self.meta['world_cm_per_unit'][2]/128.
        self.z_min_cm=-32768*self.unit_cm
        self._openings=[]
        self._mask={}
        f=self.base/'openings.json'
        if f.is_file():
            self._openings=json.loads(f.read_text())
            for g in self._openings:
                for x,y,part in g['cells_grid']:
                    self._mask[(x,y,part)]=g['id']
        self.play_bounds_cm=tuple(self.center_cm[k]+side*self.extent_cm[k] for side in (-1,1) for k in (0,1))
    def spacing(self,x_cm,y_cm):
        """Return native horizontal spacing in metres, or None outside the user data."""
        if self.fine.contains(x_cm,y_cm):return 1
        return 8 if self.coarse.contains(x_cm,y_cm) else None
    def height(self,worldXcm,worldYcm,*,fine_only=False,triangular=False):
        """Underlying landscape in cm, including masked areas. Check has_opening for voids."""
        x,y=worldXcm,worldYcm
        if self.fine.contains(x,y):g=self.fine
        elif not fine_only and self.coarse.contains(x,y):g=self.coarse
        else:raise ValueError(f'{self.key} does not contain ({x},{y}) cm at requested spacing')
        return (g.sample(x,y,triangular)-32768.)*self.unit_cm
    @property
    def openings(self):
        """List of connected LOD0 openings, with XY loops in Airshift local metres.

        The loops do not duplicate the closing point. They describe cuts in
        the landscape only. No floor, wall or ceiling is implied.
        """
        x0,y0=((a-b)*.01 for a,b in zip(self.limits_cm,self.origin_xy_cm))
        return [dict(id=q['id'],area_m2=q['area_m2'],
                    bounds_m=tuple(a+b for a,b in zip((x0,y0,x0,y0),q['bounds_grid'])),
                    rings_m=[[(x+x0,y+y0) for x,y in ring] for ring in q['rings_grid']])
                for q in self._openings]

    def opening_id(self,worldXcm,worldYcm):
        """One-based opening ID at a world-space point or 0 elsewhere.

        Positive-X side of each diagonal uses face 0. Exact grid-line points
        use the square on the greater-coordinate side.
        """
        gx=(worldXcm-self.limits_cm[0])*.01;gy=(worldYcm-self.limits_cm[1])*.01
        if abs(gx-round(gx))<1e-9:gx=round(gx)
        if abs(gy-round(gy))<1e-9:gy=round(gy)
        x=math.floor(gx);y=math.floor(gy)
        return self._mask.get((x,y,int(gy-y>gx-x+1.e-9)),0)

    def has_opening(self,worldXcm,worldYcm):
        return bool(self.opening_id(worldXcm,worldYcm))

    def opening_local(self,x_m,y_m):
        return self.has_opening(x_m*100.+self.origin_xy_cm[0],y_m*100.+self.origin_xy_cm[1])

    def centered_on(self,bounds_cm):
        """Share the height grid, and put the local XY origin at a crop midpoint.

        The real world coordinates, config center_cm, play bounds and height
        calculation stay unchanged. All objects must use this same copy for local()
        and world(), including routes and the camera.
        """
        a,b,c,d=bounds_cm
        if not (a<c and b<d):raise ValueError('Invalid bounds')
        t=copy.copy(self)
        t.origin_xy_cm=((a+c)/2.,(b+d)/2.)
        return t
    def local(self,x_cm,y_cm,z_cm=None):
        """Airshift metres relative to origin_xy_cm and the hard Z minimum."""
        if z_cm is None:z_cm=self.height(x_cm,y_cm)
        return ((x_cm-self.origin_xy_cm[0])*.01,(y_cm-self.origin_xy_cm[1])*.01,(z_cm-self.z_min_cm)*.01)
    def world(self,x_m,y_m,z_m):
        return (x_m*100.+self.origin_xy_cm[0],y_m*100.+self.origin_xy_cm[1],z_m*100.+self.z_min_cm)

@lru_cache(maxsize=2)
def load(key,directory=None):
    return Terrain(key,directory)

if __name__=='__main__':
    for key in ('iceland','spacecenter'):
        field=load(key)
        x,y,z=field.center_cm
        print(key,'UI centre',field.center_cm,'centre landscape Z',field.height(x,y),'bounds',field.play_bounds_cm,'Z offset',field.z_min_cm)
