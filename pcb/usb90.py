"""Half-section quasi-static linear triangle FEM. Dimensions in mm.
Requires numpy and scipy. Odd-mode symmetry is grounded. Remote boundaries are insulating.
Reference plane and side grounds at 0 V, feed at 1 V. See README.md."""
import numpy as np
from scipy.sparse import coo_matrix
from scipy.sparse.linalg import spsolve
def solve(width,gap,ground=.20,n=14,etch=.025,extent=4.,h=.2104,dk=4.4):
    left=gap/2
    a=left+width
    b=a+ground
    t=.035
    mask=.03048
    top=t+.01524
    def grid(bounds,counts):
        return np.r_[np.concatenate([l+(r-l)*(.5-.5*np.cos(np.arange(k)*np.pi/k)) for l,r,k in zip(bounds,bounds[1:],counts)]),bounds[-1]]
    x=grid([0,left,a,b,b+.25,extent],[n,2*n,2*n,n,2*n])
    y=grid([-h,0,mask,t,top,top+.25,extent],[2*n,n,max(3,n//3),n,2*n,2*n])
    X,Y=np.meshgrid(x,y)
    # Taper signal and ground walls, with short sloped mask shoulders in the gaps.
    shift=etch/2*np.clip(Y/t,0,1)
    xx=X+shift*np.interp(X,[0,left,a,b,extent],[0,1,-1,1,0])
    # Map the top of the mask onto a 25 um shoulder beside each trace.
    depth=np.interp(X,[0,left-.025,left,a,a+.025,b-.025,b,extent],[1,1,0,0,1,1,0,0])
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
    fixed=(X==0)|(Y==-h)|(copper&(((X>=left)&(X<=a))|(X>=b)))
    free=np.flatnonzero(~fixed.ravel())
    def cap(er):
        M=coo_matrix(((K*er[:,None,None]).ravel(),(tri.repeat(3,axis=1).ravel(),np.tile(tri,(1,3)).ravel())),shape=(X.size,X.size)).tocsr()
        V=(copper&((X>=left)&(X<=a))).astype(float).ravel()
        V[free]=spsolve(M[free,:][:,free],-(M@V)[free])
        return 8.8541878128e-12*(V@(M@V))
    c0=cap(np.ones_like(eps))
    c=cap(eps)
    return 2/(299792458*np.sqrt(c*c0)),c/c0

if __name__=="__main__":
    from scipy.optimize import brentq
    from rf50 import solve as single
    pitch=.400
    root=brentq(lambda w:solve(w,pitch-w,.15,n=22)[0]-90,.22,.25)
    print(f"At 0.400 mm pitch and 0.150 mm ground clearance, width {root:.5f} mm (mesh 22)")
    for n in [18,30,44]:
        z,dk=solve(.237,.163,.15,n=n)
        print(f"Mesh {n}: Zdiff {z:.3f} ohm, effective Dk {dk:.3f}")
    print("Rectangular copper:",solve(.237,.163,.15,n=24,etch=0)[0])
    print("Single-ended breakout estimate:",single(.344,.15,n=30)[0])
