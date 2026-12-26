"""Runs the project shaders in a separate OpenGL host: writes screenshots to ./cap and prints GPU timings.

Setup: pip install glfw PyOpenGL numpy pillow
Usage: python docs/benchmark.py src
"""
import os
os.makedirs("cap", exist_ok=True)
import re,sys,time,glfw,numpy as np
from OpenGL.GL import *
from PIL import Image
import OpenGL; 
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
 disp=prog((V,rd('0_display.vert')),(F,rd('0_display.frag'))),comp=prog((C,rd('0_particle.comp'))),part=prog((V,rd('0_particle.vert')),(F,rd('0_particle.frag'))))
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
cube,plane=vao(verts('InitCube')),vao(verts('InitPlane')); empty=glGenVertexArrays(1)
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
    global W,H,gc,gn,gd,gf,oc,of; W,H=w,h; gc,gn,gd=tex(GL_RGBA8,w,h),tex(GL_RGBA16F,w,h),tex(GL_DEPTH_COMPONENT32,w,h); gf=fbo([gc,gn],gd); oc=tex(GL_RGBA8,w,h); of=fbo([oc],tex(GL_DEPTH_COMPONENT32,w,h))
N=1000000; rng=np.random.default_rng(1); a=np.zeros((N,12),'f4'); a[:,0:3]=rng.uniform(-5,5,(N,3)); a[:,3]=rng.uniform(1,2,N); a[:,4:7]=rng.uniform(-1,1,(N,3)); a[:,7]=rng.uniform(.1,.3,N); a[:,8:]=(95/255,166/255,238/255,1)
ssbo=glGenBuffers(1); glBindBuffer(GL_SHADER_STORAGE_BUFFER,ssbo); glBufferData(GL_SHADER_STORAGE_BUFFER,a.nbytes,a,GL_DYNAMIC_DRAW); glBindBufferBase(GL_SHADER_STORAGE_BUFFER,0,ssbo)
cam=dict(p=(0,0,15.),yaw=-90,pitch=0); fr=0; q=glGenQueries(6); timing=False
def st(k):
    if timing: glQueryCounter(int(q[k]),GL_TIMESTAMP)
def draw(p,send):
    t=3.2
    def mat(c,r,w=0): 
        if send: f(p,'uColor',*c,1.); f(p,'uRoughness',r); i1(p,'bIsWater',w)
    def d(v,m): m4(p,'uModel',m); glBindVertexArray(v); glDrawArrays(GL_TRIANGLES,0,36)
    mat((.55,.27,.07),.85); d(cube,tr(t,-1,0)); d(cube,tr(t,1,0))
    mat((.11,.32,.22),.75); [d(cube,tr(*x)) for x in((t+2,1,0),(t-2,1,0),(t,1,2),(t,1,-2),(t,3,0))]
    mat((.66,.88,1.),.05,1); send and f(p,'iTime',fr*.016); d(plane,tr(0,-1.7,.7))
    mat((.56,.41,.14),.9); [d(plane,tr(x,0,.7,(.5,2.5,1.1))) for x in(-7,7)]
def cammat():
    y,p=np.radians(cam['yaw']),np.radians(cam['pitch']); fw=np.array([np.cos(y)*np.cos(p),np.sin(p),np.sin(y)*np.cos(p)]); e=np.array(cam['p'],float); return look(e,e+fw,(0,1,0)),persp(W/H)
glEnable(GL_DEPTH_TEST); glEnable(GL_PROGRAM_POINT_SIZE)
def frame(n):
    global fr; fr+=1; v,pr=cammat(); st(0)
    glBindFramebuffer(GL_FRAMEBUFFER,smf); glUseProgram(P['shadow']); glViewport(0,0,2048,2048); glClear(GL_DEPTH_BUFFER_BIT)
    L=norm((1,-1,.6)); ls=ortho(20,.1,50)@look(-L*25,(0,0,0),(0,1,0)); m4(P['shadow'],'uLightSpaceMatrix',ls); draw(P['shadow'],False); glViewport(0,0,W,H); st(1)
    c=P['comp']; glUseProgram(c); f(c,'uDeltaTime',.016); m4(c,'uView',v); m4(c,'uProjection',pr)
    for k,t in enumerate((gn,gc,gd)): glActiveTexture(GL_TEXTURE0+k); glBindTexture(GL_TEXTURE_2D,t)
    i1(c,'uActiveParticleCount',n); f(c,'uParticleColor',95/255,166/255,238/255); i1(c,'uIsColorManual',0); glDispatchCompute((n+255)//256,1,1); glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT|GL_VERTEX_ATTRIB_ARRAY_BARRIER_BIT); st(2)
    g=P['geo']; glClearColor(.2,.2,.2,1); glBindFramebuffer(GL_FRAMEBUFFER,gf); glUseProgram(g); glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D,sm); glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT)
    m4(g,'uLightSpaceMatrix',ls); f(g,'uLightDir',*L); f(g,'uLightColor',1.,1.,1.,1.); f(g,'uLightIntensity',1.); m4(g,'uView',v); m4(g,'uProjection',pr); f(g,'uCameraPos',*cam['p']); draw(g,True); st(3)
    d=P['disp']; glBindFramebuffer(GL_FRAMEBUFFER,of); glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT); glUseProgram(d)
    for k,t in enumerate((gn,gc,gd)): glActiveTexture(GL_TEXTURE0+k); glBindTexture(GL_TEXTURE_2D,t)
    m4(d,'uView',v); m4(d,'uProjection',pr); f(d,'uCameraPos',*cam['p']); glBindVertexArray(empty); glDrawArrays(GL_TRIANGLE_STRIP,0,4); st(4)
    p=P['part']; glUseProgram(p); m4(p,'uView',v); m4(p,'uProjection',pr); m4(p,'uModel',np.eye(4)); glDisable(GL_DEPTH_TEST); glDrawArrays(GL_POINTS,0,n); glEnable(GL_DEPTH_TEST); st(5)
def run(k,n): [frame(n) for _ in range(k)]
def shot(n):
    glBindFramebuffer(GL_FRAMEBUFFER,of); glPixelStorei(GL_PACK_ALIGNMENT,1); b=glReadPixels(0,0,W,H,GL_RGB,GL_UNSIGNED_BYTE); Image.frombytes('RGB',(W,H),b).transpose(Image.FLIP_TOP_BOTTOM).save(f'cap/{n}.png'); print('shot',n,'err',glGetError())
def get(t,fmt,c,w,h): glBindTexture(GL_TEXTURE_2D,t); return np.frombuffer(glGetTexImage(GL_TEXTURE_2D,0,fmt,GL_FLOAT,outputType=bytes),'f4').reshape(h,w,c)[::-1]
def parts(n): glBindBuffer(GL_SHADER_STORAGE_BUFFER,ssbo); return np.frombuffer(bytes(glGetBufferSubData(GL_SHADER_STORAGE_BUFFER,0,n*48)),'f4').reshape(n,12).copy()
def setcam(p,y,pi): cam.update(p=p,yaw=y,pitch=pi)
sv=lambda n,x: Image.fromarray((np.clip(x,0,1)*255).astype('u1')).save(f'cap/{n}.png')
def variant(k,v,fr_,a,b): s=rd(fr_); assert a in s; P[k]=prog((V,rd(v)),(F,s.replace(a,b)))
size(1920,1080)
print('F0 as shipped',(lambda b:(glGetUniformfv(P['disp'],U(P['disp'],'F0'),b),list(b)))((GLfloat*3)())[1])
run(240,100000); shot('default_100k')
sv('g_color',get(gc,GL_RGBA,4,W,H)[...,:3]); nr=get(gn,GL_RGBA,4,W,H); sv('g_normal',nr[...,:3]*.5+.5); sv('g_rough',nr[...,3]); d=get(gd,GL_DEPTH_COMPONENT,1,W,H)[...,0]; z=.2*100/(100.1-(2*d-1)*99.9); sv('g_depth',np.where(d<1,1-(z-8)/16,0))
# collisions: how far behind the visible surface are bouncing particles?
n=100000; A=parts(n); frame(n); B=parts(n); v,pr=cammat()
p4=np.c_[A[:,:3],np.ones(n)]@(pr@v).T; w=p4[:,3]; ndc=p4[:,:3]/w[:,None]; uv=ndc[:,:2]*.5+.5; on=(uv>0).all(1)&(uv<1).all(1)
D=d[::-1]; s=D[np.clip((uv[:,1]*H).astype(int),0,H-1),np.clip((uv[:,0]*W).astype(int),0,W-1)]
hit=on&(ndc[:,2]*.5+.5>s)&(ndc[:,2]*.5+.5<s+np.linalg.norm(A[:,4:7],axis=1)*.016); zs=.2*100/(100.1-(2*s-1)*99.9); gap=(w-zs)[hit&(w>0)]
print('COLL hits/frame',hit.sum(),'behind camera',(hit&(w<=0)).sum(),'gap pct',np.percentile(gap,[10,50,90]),'share gap>0.5',(gap>.5).mean())
rej=on&(w>0)&(ndc[:,2]*.5+.5>s)&~hit; print('occluded but rejected by thickness',rej.sum())
# respawn determinism
seen=[set() for _ in range(2000)]; prev=parts(2000); births=0
for _ in range(500):
    frame(2000); c=parts(2000); r=np.where(c[:,3]>prev[:,3])[0]; births+=len(r); [seen[k].add(tuple(c[k,:3])) for k in r]; prev=c
print('RESPAWN births',births,'max distinct spawn points for one particle',max(map(len,seen)),'seed mult',int(np.float32(.016)*np.float32(1000)))
run(240,1000000); shot('default_1m')
setcam((-3,3.5,13),-65,-14); run(240,100000); shot('hero'); run(2,0); shot('hero_dry')
setcam((0,.2,14),-82,-8); run(3,0); shot('ssr_on'); on_=np.array(Image.open('cap/ssr_on.png')).astype(int)
variant('disp','0_display.vert','0_display.frag','0.85 * edgeFade','0.0 * edgeFade'); run(1,0); shot('ssr_off')
variant('disp','0_display.vert','0_display.frag','0.85 * edgeFade','0.85 * edgeFade'); f(P['disp'],'F0',.02,.02,.02); run(1,0); shot('ssr_f0')
P['disp']=prog((V,rd('0_display.vert')),(F,rd('0_display.frag')))
setcam((9.5,3.5,5.5),-115,-42); run(3,0); shot('sh_poisson'); variant('geo','0_geometry.vert','0_geometry.frag','spread = 2.5','spread = 0.0'); run(3,0); shot('sh_hard')
P['geo']=prog((V,rd('0_geometry.vert')),(F,rd('0_geometry.frag')))
print('t',time.time()-T0)
setcam((0,0,15.),-90,0); size(2048,1536)
for n in(1,1000,10000,100000,250000,500000,1000000):
    timing=False; run(170,n); timing=True; R=[]
    for _ in range(200): frame(n); glFinish(); t=[glGetQueryObjectui64v(int(x),GL_QUERY_RESULT) for x in q]; t=[int(np.asarray(x).ravel()[0]) for x in t]; R.append(np.diff(t)/1e6)
    R=np.array(R); print('BENCH',n,'shadow/comp/geo/ssr/part',np.round(np.median(R,0),3),'total med',round(np.median(R.sum(1)),3),'p95',round(np.percentile(R.sum(1),95),3))
print('err',glGetError(),'t',time.time()-T0)
