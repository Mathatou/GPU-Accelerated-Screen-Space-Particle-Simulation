"""Runs the project shaders in a separate OpenGL host: writes screenshots to ./cap and prints GPU timings.

Setup: pip install glfw PyOpenGL numpy pillow
Usage: python docs/benchmark.py src
"""
import os
os.makedirs("cap", exist_ok=True)
import re,sys,time,glfw,numpy as np
from OpenGL.GL import *
from PIL import Image, ImageDraw
import OpenGL
SRC=sys.argv[1]; T0=time.time()
def rd(f): return open(f'{SRC}/shaders/{f}',encoding='utf-8').read()
glfw.init(); glfw.window_hint(glfw.VISIBLE,0); glfw.window_hint(glfw.CONTEXT_VERSION_MAJOR,4); glfw.window_hint(glfw.CONTEXT_VERSION_MINOR,5)
glfw.window_hint(glfw.OPENGL_PROFILE,glfw.OPENGL_CORE_PROFILE)
win=glfw.create_window(64,64,'cap',None,None); glfw.make_context_current(win); glfw.swap_interval(0)
print('GL',glGetString(GL_RENDERER).decode(),glGetString(GL_VERSION).decode())
def prog(*sh):
    p=glCreateProgram()
    for t,s in sh:
        o=glCreateShader(t); glShaderSource(o,s); glCompileShader(o)
        if not glGetShaderiv(o,GL_COMPILE_STATUS): print('COMPILE FAIL',glGetShaderInfoLog(o)); sys.exit(1)
        glAttachShader(p,o)
    glLinkProgram(p)
    if not glGetProgramiv(p,GL_LINK_STATUS): print('LINK FAIL',glGetProgramInfoLog(p)); sys.exit(1)
    return p
V,F,C=GL_VERTEX_SHADER,GL_FRAGMENT_SHADER,GL_COMPUTE_SHADER
P=dict(shadow=prog((V,rd('shadow.vert')),(F,rd('shadow.frag'))),geo=prog((V,rd('0_geometry.vert')),(F,rd('0_geometry.frag'))),
 disp=prog((V,rd('0_display.vert')),(F,rd('0_display.frag'))),light=prog((V,rd('0_display.vert')),(F,rd('0_light.frag'))),comp=prog((C,rd('0_particle.comp'))),part=prog((V,rd('0_particle.vert')),(F,rd('0_particle.frag'))))
U=lambda p,n: glGetUniformLocation(p,n)
def m4(p,n,m): glProgramUniformMatrix4fv(p,U(p,n),1,GL_TRUE,m.astype('f4'))
def f(p,n,*v): [glProgramUniform1f,None,glProgramUniform3f,glProgramUniform4f][len(v)-1](p,U(p,n),*v)
def i1(p,n,v): glProgramUniform1i(p,U(p,n),v)
def norm(v): v=np.array(v,float); return v/np.linalg.norm(v)
def look(e,c,u):
    fw=norm(np.subtract(c,e)); s=norm(np.cross(fw,u)); up=np.cross(s,fw); m=np.eye(4); m[0,:3]=s;m[1,:3]=up;m[2,:3]=-fw; m[:3,3]=-m[:3,:3]@np.array(e,float); return m
def persp(a,n=.1,fa=100.):
    t=1/np.tan(np.radians(45)/2); return np.array([[t/a,0,0,0],[0,t,0,0],[0,0,-(fa+n)/(fa-n),-2*fa*n/(fa-n)],[0,0,-1,0]])
def ortho(s,n,fa): return np.array([[1/s,0,0,0],[0,1/s,0,0],[0,0,-2/(fa-n),-(fa+n)/(fa-n)],[0,0,0,1]])
def tr(x,y,z,s=(1,1,1)): m=np.diag([*s,1.]); m[:3,3]=(x,y,z); return m
cpp=open(f'{SRC}/scene.cpp',encoding='utf-8').read()
def verts(fn):
    b=cpp[cpp.index('void Scene::'+fn):]; b=b[b.index('vertices = {')+12:]; b=re.sub(r'//.*','',b[:b.index('};')]); a=np.array([float(x) for x in re.findall(r'-?\d+\.\d+',b)],'f4'); assert a.size==216,a.size; return a
def vao(a):
    v=glGenVertexArrays(1); glBindVertexArray(v); b=glGenBuffers(1); glBindBuffer(GL_ARRAY_BUFFER,b); glBufferData(GL_ARRAY_BUFFER,a.nbytes,a,GL_STATIC_DRAW)
    for k in(0,1): glEnableVertexAttribArray(k); glVertexAttribPointer(k,3,GL_FLOAT,False,24,ctypes.c_void_p(12*k))
    return v
import ctypes
def num(rx): return float(re.search(rx,cpp).group(1))
WT,WB,WY=num(r'yTop = (-?[\d.]+)f'),num(r'yBottom = (-?[\d.]+)f'),num(r'vec3\(0\.0f, (-?[\d.]+)f, 0\.7f\)')
def water():   # same mesh as Scene::InitWater
    o=[]
    for i in range(80):
        x0=-10+i*.25; x1=x0+.25
        for j in range(40):
            z0=-5+j*.25; z1=z0+.25
            for x,z in((x0,z0),(x1,z0),(x1,z1),(x1,z1),(x0,z1),(x0,z0)): o+=[x,WT,z,0,1,0]
        for sd in(1,-1):
            for x,y in((x0,WB),(x1,WB),(x1,WT),(x1,WT),(x0,WT),(x0,WB)): o+=[x,y,5*sd,0,0,sd]
    return np.array(o,'f4')
cube,plane,river=vao(verts('InitCube')),vao(verts('InitPlane')),vao(water()); empty=glGenVertexArrays(1)
def tex(fmt,w,h):
    t=glGenTextures(1); glBindTexture(GL_TEXTURE_2D,t); glTexStorage2D(GL_TEXTURE_2D,1,fmt,w,h); return t   # GL default sampler state, as in the app
def fbo(cols,d):
    b=glGenFramebuffers(1); glBindFramebuffer(GL_FRAMEBUFFER,b)
    for k,c in enumerate(cols): glFramebufferTexture(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0+k,c,0)
    glFramebufferTexture(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,d,0)
    if cols: glDrawBuffers(len(cols),[GL_COLOR_ATTACHMENT0+k for k in range(len(cols))])
    else: glDrawBuffer(GL_NONE)
    assert glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE; return b
sm=tex(GL_DEPTH_COMPONENT32,2048,2048)
for k,v in((GL_TEXTURE_MIN_FILTER,GL_LINEAR),(GL_TEXTURE_MAG_FILTER,GL_LINEAR),(GL_TEXTURE_COMPARE_MODE,GL_COMPARE_REF_TO_TEXTURE),(GL_TEXTURE_COMPARE_FUNC,GL_LEQUAL),(GL_TEXTURE_WRAP_S,GL_CLAMP_TO_BORDER),(GL_TEXTURE_WRAP_T,GL_CLAMP_TO_BORDER)): glTexParameteri(GL_TEXTURE_2D,k,v)
glTexParameterfv(GL_TEXTURE_2D,GL_TEXTURE_BORDER_COLOR,[1,1,1,1]); smf=fbo([],sm)
def size(w,h):
    global W,H,gc,gn,gd,gf,oc,of,lt,lf; W,H=w,h; gc,gn,gd=tex(GL_RGBA8,w,h),tex(GL_RGBA16F,w,h),tex(GL_DEPTH_COMPONENT32,w,h); gf=fbo([gc,gn],gd); lt=tex(GL_RGBA16F,w,h); lf=fbo([lt],tex(GL_DEPTH_COMPONENT32,w,h)); oc=tex(GL_RGBA8,w,h); of=fbo([oc],tex(GL_DEPTH_COMPONENT32,w,h))
N=1000000; rng=np.random.default_rng(1); a=np.zeros((N,12),'f4'); a[:,0:3]=rng.uniform(-5,5,(N,3)); a[:,3]=rng.uniform(1,2,N); a[:,4:7]=rng.uniform(-1,1,(N,3)); a[:,7]=rng.uniform(.1,.3,N); a[:,8:]=(95/255,166/255,238/255,1)
ssbo=glGenBuffers(1); glBindBuffer(GL_SHADER_STORAGE_BUFFER,ssbo); glBufferData(GL_SHADER_STORAGE_BUFFER,a.nbytes,a,GL_DYNAMIC_DRAW); glBindBufferBase(GL_SHADER_STORAGE_BUFFER,0,ssbo)
vis,cmd=glGenBuffers(2)   # list of visible drops and the indirect draw command, as in Scene::InitParticleBuffer
for b,z in((vis,4*N),(cmd,16)): glBindBuffer(GL_SHADER_STORAGE_BUFFER,b); glBufferData(GL_SHADER_STORAGE_BUFFER,z,None,GL_DYNAMIC_DRAW)
glBindBufferBase(GL_SHADER_STORAGE_BUFFER,1,vis); glBindBufferBase(GL_SHADER_STORAGE_BUFFER,2,cmd); glBindBuffer(GL_DRAW_INDIRECT_BUFFER,cmd); culling=True
def drawn(): return int(np.frombuffer(bytes(glGetBufferSubData(GL_DRAW_INDIRECT_BUFFER,0,16)),'u4')[0])//2
cam=dict(p=(0,0,15.),yaw=-90,pitch=0); fr=0; q=glGenQueries(7); timing=False
def st(k):
    if timing: glQueryCounter(int(q[k]),GL_TIMESTAMP)
CC=re.search(r'rotatingCubeCenter\{(-?[\d.]+)f, (-?[\d.]+)f, (-?[\d.]+)f\}',open(f'{SRC}/scene.hpp',encoding='utf-8').read()); CC=np.array([float(x) for x in CC.groups()])
SPEED=num(r'cubeRotationSpeed = glm::radians\(([\d.]+)f\)'); AXIS=norm([float(x) for x in re.search(r'cubeRotationSpeed, glm::vec3\(([\d.]+)f, ([\d.]+)f, ([\d.]+)f\)',cpp).groups()])
def spin():   # rotation of the cube in the frame drawn last
    an=np.radians(fr*.016*SPEED); K=np.array([[0,-AXIS[2],AXIS[1]],[AXIS[2],0,-AXIS[0]],[-AXIS[1],AXIS[0],0]]); return np.eye(3)+np.sin(an)*K+(1-np.cos(an))*K@K
def draw(p,send):
    t=3.2
    def mat(c,r,w=0): 
        if send: f(p,'uColor',*c,1.); f(p,'uRoughness',r); i1(p,'bIsWater',w)
    def d(v,m,n=36): m4(p,'uModel',m); glBindVertexArray(v); glDrawArrays(GL_TRIANGLES,0,n)
    mat((.55,.27,.07),.85); d(cube,tr(t,-1,0)); d(cube,tr(t,1,0))
    mat((.11,.32,.22),.75); [d(cube,tr(*x)) for x in((t+2,1,0),(t-2,1,0),(t,1,2),(t,1,-2),(t,3,0))]
    m=tr(*CC); m[:3,:3]=spin(); mat((.8,.25,.2),.6); d(cube,m)
    mat((.66,.88,1.),.05,1); send and f(p,'iTime',fr*.016); d(river,tr(0,WY,.7),80*42*6)
    mat((.56,.41,.14),.9); [d(plane,tr(x,0,.7,(.5,2.5,1.1))) for x in(-7,7)]
def cammat():
    y,p=np.radians(cam['yaw']),np.radians(cam['pitch']); fw=np.array([np.cos(y)*np.cos(p),np.sin(p),np.sin(y)*np.cos(p)]); e=np.array(cam['p'],float); return look(e,e+fw,(0,1,0)),persp(W/H)
glEnable(GL_DEPTH_TEST); 
def frame(n):
    global fr; fr+=1; v,pr=cammat(); st(0)
    glBindFramebuffer(GL_FRAMEBUFFER,smf); glUseProgram(P['shadow']); glViewport(0,0,2048,2048); glClear(GL_DEPTH_BUFFER_BIT)
    L=norm((1,-1,.6)); ls=ortho(20,.1,50)@look(-L*25,(0,0,0),(0,1,0)); m4(P['shadow'],'uLightSpaceMatrix',ls); draw(P['shadow'],False); glViewport(0,0,W,H); st(1)
    c=P['comp']; glUseProgram(c); f(c,'uDeltaTime',.016); i1(c,'uFrameCounter',fr); f(c,'uCameraPos',*cam['p']); m4(c,'uView',v); m4(c,'uProjection',pr)
    for k,t in enumerate((gn,gc,gd)): glActiveTexture(GL_TEXTURE0+k); glBindTexture(GL_TEXTURE_2D,t)
    i1(c,'uActiveParticleCount',n); f(c,'uParticleColor',95/255,166/255,238/255); i1(c,'uIsColorManual',0); i1(c,'uHighlightCubeHits',0); f(c,'uCubeCenter',*CC); glBufferSubData(GL_DRAW_INDIRECT_BUFFER,0,16,np.array([0,1,0,0],'u4')); glDispatchCompute((n+255)//256,1,1); glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT|GL_COMMAND_BARRIER_BIT); st(2)
    g=P['geo']; glClearColor(.2,.2,.2,1); glBindFramebuffer(GL_FRAMEBUFFER,gf); glUseProgram(g); glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D,sm); glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT)
    m4(g,'uView',v); m4(g,'uProjection',pr); draw(g,True); st(3)
    l=P['light']; glBindFramebuffer(GL_FRAMEBUFFER,lf); glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT); glUseProgram(l)
    for k,t in enumerate((gc,gn,gd,sm)): glActiveTexture(GL_TEXTURE0+k); glBindTexture(GL_TEXTURE_2D,t)
    m4(l,'uLightSpaceMatrix',ls); f(l,'uLightDir',*L); f(l,'uLightColor',1.,1.,1.,1.); f(l,'uLightIntensity',1.); m4(l,'uView',v); m4(l,'uProjection',pr); f(l,'uCameraPos',*cam['p']); glBindVertexArray(empty); glDrawArrays(GL_TRIANGLE_STRIP,0,4); st(4)
    d=P['disp']; glBindFramebuffer(GL_FRAMEBUFFER,of); glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT); glUseProgram(d)
    for k,t in enumerate((gn,lt,gd)): glActiveTexture(GL_TEXTURE0+k); glBindTexture(GL_TEXTURE_2D,t)
    m4(d,'uView',v); m4(d,'uProjection',pr); f(d,'uCameraPos',*cam['p']); glBindVertexArray(empty); glDrawArrays(GL_TRIANGLE_STRIP,0,4); st(5)
    p=P['part']; glUseProgram(p); m4(p,'uView',v); m4(p,'uProjection',pr); m4(p,'uModel',np.eye(4)); glDrawArraysIndirect(GL_LINES,None) if culling else glDrawArrays(GL_LINES,0,2*n); st(6)
def run(k,n): [frame(n) for _ in range(k)]
def shot(n):
    glBindFramebuffer(GL_FRAMEBUFFER,of); glPixelStorei(GL_PACK_ALIGNMENT,1); b=glReadPixels(0,0,W,H,GL_RGB,GL_UNSIGNED_BYTE); Image.frombytes('RGB',(W,H),b).transpose(Image.FLIP_TOP_BOTTOM).save(f'cap/{n}.png'); print('shot',n,'err',glGetError())
def get(t,fmt,c,w,h): glBindTexture(GL_TEXTURE_2D,t); return np.frombuffer(glGetTexImage(GL_TEXTURE_2D,0,fmt,GL_FLOAT,outputType=bytes),'f4').reshape(h,w,c)[::-1]
def parts(n): glBindBuffer(GL_SHADER_STORAGE_BUFFER,ssbo); return np.frombuffer(bytes(glGetBufferSubData(GL_SHADER_STORAGE_BUFFER,0,n*48)),'f4').reshape(n,12).copy()
def setcam(p,y,pi): cam.update(p=p,yaw=y,pitch=pi)
sv=lambda n,x: Image.fromarray((np.clip(x,0,1)*255).astype('u1')).save(f'cap/{n}.png')
def variant(k,v,fr_,a,b): s=rd(fr_); assert a in s; P[k]=prog((V,rd(v)),(F,s.replace(a,b)))
size(1920,1080)
run(240,100000); shot('default_100k')
sv('g_color',get(gc,GL_RGBA,4,W,H)[...,:3]); sv('g_lit',get(lt,GL_RGBA,4,W,H)[...,:3]); nr=get(gn,GL_RGBA,4,W,H); sv('g_normal',nr[...,:3]*.5+.5); sv('g_rough',nr[...,3]); d=get(gd,GL_DEPTH_COMPONENT,1,W,H)[...,0]; z=.2*100/(100.1-(2*d-1)*99.9); sv('g_depth',np.where(d<1,1-(z-8)/16,0))
# collisions, checked against the real geometry (the shader only knows the depth and normal images)
BOX=[((x-1,y-1,z-1),(x+1,y+1,z+1)) for x,y,z in((3.2,-1,0),(3.2,1,0),(5.2,1,0),(1.2,1,0),(3.2,1,2),(3.2,1,-2),(3.2,3,0))]
BOX+=[((x-5,-2.25,-4.8),(x+5,-1.25,6.2)) for x in(-7,7)]+[((-10,WY+WB+.1,-4.3),(10,WY+WT+.1,5.7))]
def sdf(P):   # signed distance to the nearest box: negative inside
    best=np.full(len(P),1e9)
    for lo,hi in BOX:
        lo,hi=np.array(lo),np.array(hi); q=np.abs(P-(lo+hi)/2)-(hi-lo)/2; best=np.minimum(best,np.linalg.norm(np.maximum(q,0),axis=1)+np.minimum(q.max(1),0))
    q=np.abs((P-CC)@spin())-1   # the rotating cube, in its own axes
    return np.minimum(best,np.linalg.norm(np.maximum(q,0),axis=1)+np.minimum(q.max(1),0))
def collisions(name,n=100000,frames=60):
    run(200,n); A=parts(n); D=[]; entered=hit=0; was=None
    for _ in range(frames):
        d=sdf(A[:,:3]); frame(n); B=parts(n); alive=np.abs(A[:,3]-B[:,3]-.016)<1e-4; free=A[:,4:7]-[0,9.81*.016,0]
        bounce=alive&(np.abs(B[:,4:7]-free).max(1)>1e-3); D.append(np.abs(d[bounce]))
        if was is not None: e=alive&(was>0)&(d<0)&ok; entered+=e.sum(); hit+=(e&bounce).sum()
        was,ok,A=d,alive,B
    D=np.concatenate(D); print('COLL',name,'bounces/frame',round(len(D)/frames),'distance to real surface p50/p90/p99',np.round(np.percentile(D,[50,90,99]),3),'share >0.5',round((D>.5).mean(),4),'| drops entering a solid that bounce',round(hit/max(entered,1),3),'of',entered)
collisions('start view')
setcam((-3,3.5,14),-75,-14); collisions('raised view'); setcam((0,0,15.),-90,0); run(100,100000)
# bounces off the rotating cube: compare the new direction with the reflection about its real faces
def cubetest(n=300000,frames=120):
    run(200,n); A=parts(n); near=[]; anyf=[]; edge=[]
    for _ in range(frames):
        R=spin(); frame(n); B=parts(n); alive=np.abs(A[:,3]-B[:,3]-.016)<1e-4; free=A[:,4:7]-[0,9.81*.016,0]
        l=(A[:,:3]-CC)@R; k=alive&(np.abs(B[:,4:7]-free).max(1)>1e-3)&(np.abs(l).max(1)<1.02); A,l,v,o=B,np.abs(l[k]),A[k,4:7],B[k,4:7]+[0,9.81*.016,0]
        e=[]   # angle to the reflection about each face direction
        for m in R.T: w=v-2*(v@m)[:,None]*m; e.append(np.degrees(np.arccos(np.clip((w*o).sum(1)/np.linalg.norm(w,axis=1)/np.linalg.norm(o,axis=1),-1,1))))
        e=np.array(e).T; near.append(e[np.arange(len(l)),l.argmax(1)]); anyf.append(e.min(1)); edge.append(1-np.sort(l,1)[:,1])
    near,anyf,edge=map(np.concatenate,(near,anyf,edge)); print('CUBE bounces',len(near),'| within 1 deg of the reflection about the nearest face',round((near<1).mean(),3),'about any face',round((anyf<1).mean(),3),'| median distance to an edge, nearest face matches / does not',np.round([np.median(edge[near<1]),np.median(edge[near>=1])],2))
setcam((-4,3.5,9),-95,-16); cubetest(); setcam((0,0,15.),-90,0); run(100,100000)
# respawn variety
seen=[set() for _ in range(2000)]; prev=parts(2000); births=0; Bn=np.zeros(2000,int)
for _ in range(500):
    frame(2000); c=parts(2000); r=np.where(c[:,3]>prev[:,3])[0]; births+=len(r); Bn[r]+=1; [seen[k].add(tuple(c[k,:3])) for k in r]; prev=c
print('RESPAWN births',births,'distinct spawn points',sum(map(len,seen)),'particles that repeated a point',sum(len(x)<k for x,k in zip(seen,Bn)))
run(240,1000000); shot('default_1m')
setcam((-3,3.5,14),-75,-14); run(240,100000); shot('hero'); run(2,0); shot('hero_dry')
# same view, with the drops that have bounced painted red
new,cs=P['comp'],rd('0_particle.comp'); k='* reboundRatio;'; assert cs.count(k)==1
P['comp']=prog((C,cs.replace(k,k+' vParticle.color=vec4(1.0,0.1,0.05,1.0);'))); run(300,40000); shot('hits'); P['comp']=new; run(200,1000000)
# paths of drops that bounce off the cube: 9 frames before the bounce in blue, 16 after it in yellow
def px(q): c=pr@vw@np.append(q,1); return ((c[0]/c[3]+1)*W/2,(1-c[1]/c[3])*H/2)
size(1200,900); setcam((-7,3.4,8.2),-76,-13); n=150000
for name,mid in(('flat',0),('tilted',125)):   # frame of the 500-frame turn at the middle of the recording
    run(100+(mid-22-(fr+100))%500,n); X=[parts(n)]
    for k in range(44):
        frame(n); X.append(parts(n))
        if k==21: run_fr=fr; frame(0); shot('cube_'+name); fr=run_fr   # the scene without rain, at that moment
    X=np.array([x[:,:8] for x in X]); im=Image.open(f'cap/cube_{name}.png'); dr=ImageDraw.Draw(im); vw,pr=cammat(); done=0
    for t in range(17,27):
        j=np.abs(X[t+1,:,4:7]-X[t,:,4:7]+[0,9.81*.016,0]).max(1)>1e-3; j=np.where(j&(np.linalg.norm(X[t,:,:3]-CC,axis=1)<1.9)&(np.diff(X[t-9:t+17,:,3],axis=0).max(0)<0))[0]
        for i in j[:4]:
            dr.line([px(q) for q in X[t-9:t+1,i,:3]],fill=(120,190,255),width=4); dr.line([px(q) for q in X[t:t+17,i,:3]],fill=(255,230,25),width=4); x,y=px(X[t,i,:3]); dr.ellipse((x-6,y-6,x+6,y+6),fill=(255,255,255)); done+=1
    im.save(f'cap/cube_{name}.png'); print('paths drawn',name,done)
size(1920,1080); run(200,1000000)
setcam((0,.2,14),-82,-8); run(3,0); shot('ssr_on'); 
variant('disp','0_display.vert','0_display.frag','0.85 * edgeFade','0.0 * edgeFade'); run(1,0); shot('ssr_off')
P['disp']=prog((V,rd('0_display.vert')),(F,rd('0_display.frag')))
setcam((9.5,3.5,5.5),-115,-42); run(3,0); shot('sh_poisson'); variant('light','0_display.vert','0_light.frag','spread = 2.5','spread = 0.0'); run(3,0); shot('sh_hard')
P['light']=prog((V,rd('0_display.vert')),(F,rd('0_light.frag')))
setcam((-2,3.2,11),-68,-20); run(3,0); shot('lamp_on'); variant('light','0_display.vert','0_light.frag','LAMP_INTENSITY = 1.0','LAMP_INTENSITY = 0.0'); run(1,0); shot('lamp_off'); P['light']=prog((V,rd('0_display.vert')),(F,rd('0_light.frag')))
print('t',time.time()-T0)
setcam((0,0,15.),-90,0); size(2048,1536)
for n in(1,1000,10000,100000,250000,500000,1000000):
    timing=False; run(170,n); timing=True; R=[]
    for _ in range(200): frame(n); glFinish(); t=[glGetQueryObjectui64v(int(x),GL_QUERY_RESULT) for x in q]; t=[int(np.asarray(x).ravel()[0]) for x in t]; R.append(np.diff(t)/1e6)
    R=np.array(R); print('BENCH',n,'shadow/comp/geo/light/ssr/part',np.round(np.median(R,0),3),'total med',round(np.median(R.sum(1)),3),'p95',round(np.percentile(R.sum(1),95),3))
# off-screen culling: the same drops drawn from the visible list, and all of them
cs=rd('0_particle.vert'); k='visibleIndices[gl_VertexID / 2]'; assert cs.count(k)==1; every=prog((V,cs.replace(k,'uint(gl_VertexID / 2)')),(F,rd('0_particle.frag'))); part=P['part']
def pix(): glBindFramebuffer(GL_FRAMEBUFFER,of); return np.frombuffer(glReadPixels(0,0,W,H,GL_RGB,GL_UNSIGNED_BYTE),'u1').reshape(H,W,3).copy()
still=prog((C,'#version 450\nlayout(local_size_x=1) in; void main(){}')); comp=P['comp']
for vn,cc in(('start',((0,0,15.),-90,0)),('inside the rain',((0,1.,3.),-90,0)),('raised',((-3,3.5,14),-75,-14)),('looking away',((0,0,15.),90,0))):
    setcam(*cc); timing=False; run(100,N); a=pix(); nv=drawn(); P['comp'],P['part'],culling=still,every,False; fr-=1; run(1,N); bad=int((a!=pix()).any(2).sum()); P['comp']=comp; T={}
    for _ in range(3):
        for c_ in(True,False):
            culling=c_; P['part']=part if c_ else every; timing=False; run(8,N); timing=True
            for _ in range(30): frame(N); glFinish(); t=[int(np.asarray(glGetQueryObjectui64v(int(x),GL_QUERY_RESULT)).ravel()[0]) for x in q]; T.setdefault(c_,[]).append(((t[6]-t[5])/1e6,(t[6]-t[0])/1e6))
    culling=True; P['part']=part; print('CULL',vn,'drawn',nv,'of',N,'wrong pixels',bad,'| rain draw / frame ms: all',np.median(T[False],0).round(2),'culled',np.median(T[True],0).round(2))
print('err',glGetError(),'t',time.time()-T0)
