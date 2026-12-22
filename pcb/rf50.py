"""Half-section quasi-static linear triangle FEM. Dimensions in mm.
Requires numpy and scipy. Symmetry and remote boundaries are insulating.
Reference plane and side grounds at 0 V, feed at 1 V. See README.md."""
import numpy as np
from scipy.sparse import coo_matrix
from scipy.sparse.linalg import spsolve
def solve(width,gap,n=14,etch=.025,extent=4.,h=.2104,dk=4.4):
    a=width/2
    b=a+gap
    t=.035
    mask=.03048
    top=t+.01524
    def grid(bounds,counts):
        return np.r_[np.concatenate([l+(r-l)*(.5-.5*np.cos(np.arange(k)*np.pi/k)) for l,r,k in zip(bounds,bounds[1:],counts)]),bounds[-1]]
    x=grid([0,a,b,b+.25,extent],[n,2*n,n,2*n])
    y=grid([-h,0,mask,t,top,top+.25,extent],[2*n,n,max(3,n//3),n,2*n,2*n])
    X,Y=np.meshgrid(x,y)
    # Taper signal and ground walls, with short sloped mask shoulders in the gaps.
    shift=etch/2*np.clip(Y/t,0,1)
    xx=X+shift*np.interp(X,[0,a,b,extent],[0,-1,1,0])
    # Map the top of the mask onto a 25 um shoulder beside each trace.
    depth=np.interp(X,[0,a,a+.025,b-.025,b,extent],[0,0,1,1,0,0])
    yy=Y-(top-mask)*depth*np.interp(Y,[-h,0,top,top+.25,extent],[0,0,1,0,0])
    ids=np.arange(X.size).reshape(X.shape)
    p=ids[:-1,:-1].ravel()
    m=len(x)
    tri=np.vstack((np.c_[p,p+1,p+m+1],np.c_[p,p+m+1,p+m]))
    cx=X.ravel()[tri].mean(axis=1)
    cy=Y.ravel()[tri].mean(axis=1)
    eps=np.where(cy<0,dk,np.where(cy<top,3.8,1))
    u,v=xx.ravel()[tri],yy.ravel()[tri]
    det=np.abs((u[:,1]-u[:,0])*(v[:,2]-v[:,0])-(v[:,1]-v[:,0])*(u[:,2]-u[:,0]))
    def diff(z):return np.roll(z,1,axis=1)-np.roll(z,-1,axis=1)
    grad=np.stack([diff(v),diff(u)],axis=2)
    K=(grad@grad.transpose(0,2,1))/(2*det[:,None,None])
    copper=(Y>=0)&(Y<=t)
    fixed=(Y==-h)|(copper&((X<=a)|(X>=b)))
    free=np.flatnonzero(~fixed.ravel())
    def cap(er):
        M=coo_matrix(((K*er[:,None,None]).ravel(),(tri.repeat(3,axis=1).ravel(),np.tile(tri,(1,3)).ravel())),shape=(X.size,X.size)).tocsr()
        V=(copper&(X<=a)).astype(float).ravel()
        V[free]=spsolve(M[free,:][:,free],-(M@V)[free])
        return 2*8.8541878128e-12*(V@(M@V))
    c0=cap(np.ones_like(eps))
    c=cap(eps)
    return 1/(299792458*np.sqrt(c*c0)),c/c0
if __name__=="__main__":
    from scipy.optimize import brentq
    gap=brentq(lambda g:solve(.300,g,24)[0]-50,.15,.25)
    print(f"At 0.300 mm width, estimated 50 ohm gap at mesh n=24 is {gap:.4f} mm")
    for w,g,n,e,ext in [(.18,.15,24,.025,4),(.3,.191,24,0,4),(.3,.191,24,.025,4),(.3,.191,32,.025,8),(.3,.191,40,.025,5)]:
        z,ee=solve(w,g,n,e,ext)
        print(f"W={w:.3f} gap={g:.3f} etch={e:.3f} n={n} extent={ext} mm Z0={z:.3f} ohm effective Dk={ee:.4f}")
