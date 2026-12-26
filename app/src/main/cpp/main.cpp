#include <android_native_app_glue.h>
#include <android/asset_manager.h>
#include <android/log.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <jni.h>
#define XR_USE_PLATFORM_ANDROID
#define XR_USE_GRAPHICS_API_OPENGL_ES
#include <openxr/openxr.h>
#include <openxr/openxr_platform.h>
#include <vector>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <zlib.h>
#include <algorithm>
#include <GLES2/gl2ext.h>
#include <cstdio>
#include "illusion.h"
#include "audio.h"
#define CHECK(x) do{XrResult r_=(x);if(XR_FAILED(r_)){__android_log_print(ANDROID_LOG_ERROR,"manor","%s: %d",#x,(int)r_);abort();}}while(0)

struct M{float m[16];};
static M operator*(const M&a,const M&b){M r{};for(int c=0;c<4;c++)for(int w=0;w<4;w++)for(int k=0;k<4;k++)r.m[c*4+w]+=a.m[k*4+w]*b.m[c*4+k];return r;}
static M ident(){return {{1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1}};}
static M tr(float x,float y,float z){M r=ident();r.m[12]=x;r.m[13]=y;r.m[14]=z;return r;}
static M rot(int ax,float a){M r=ident();int i=(ax+1)%3,j=(ax+2)%3;float c=cosf(a),s=sinf(a);r.m[i*4+i]=c;r.m[i*4+j]=s;r.m[j*4+i]=-s;r.m[j*4+j]=c;return r;}
static M view(XrQuaternionf q,float px,float py,float pz){
 float x=q.x,y=q.y,z=q.z,w=q.w;
 M v={{1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w),0, 2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w),0, 2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y),0, 0,0,0,1}};
 return v*tr(-px,-py,-pz);}
static M proj(XrFovf f){float l=tanf(f.angleLeft),r=tanf(f.angleRight),u=tanf(f.angleUp),d=tanf(f.angleDown),n=.05f,z=400;
 M p{};p.m[0]=2/(r-l);p.m[5]=2/(u-d);p.m[8]=(r+l)/(r-l);p.m[9]=(u+d)/(u-d);p.m[10]=-(z+n)/(z-n);p.m[11]=-1;p.m[14]=-2*z*n/(z-n);return p;}

struct V{float x,y,z;};
static V operator+(V a,V b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
static V operator-(V a,V b){return {a.x-b.x,a.y-b.y,a.z-b.z};}
static V operator*(V a,float k){return {a.x*k,a.y*k,a.z*k};}
static float dot(V a,V b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static float len(V a){return sqrtf(dot(a,a));}
static V norm(V a){float l=len(a);return l>1e-5f?a*(1/l):V{0,1,0};}
static V cross(V a,V b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
static V rotY(V v,float a){float c=cosf(a),s=sinf(a);return {c*v.x+s*v.z,v.y,-s*v.x+c*v.z};}
static M scl(float x,float y,float z){M r=ident();r.m[0]=x;r.m[5]=y;r.m[10]=z;return r;}
static M seg(V a,V b,float r){V d=b-a,y=norm(d),x=norm(cross(y,fabsf(y.y)<.9f?V{0,1,0}:V{1,0,0})),z=cross(x,y);
 return {{x.x*r,x.y*r,x.z*r,0, d.x,d.y,d.z,0, z.x*r,z.y*r,z.z*r,0, a.x,a.y,a.z,1}};}
struct Mesh{int tex,group,n;float p[10];const char*data;GLuint vao;};
struct Eye{XrSwapchain sc;int w,h;std::vector<XrSwapchainImageOpenGLESKHR> img;GLuint depth;};

static const char*VS=R"(#version 300 es
precision highp float;uniform mat4 vp,m;uniform vec3 eye;uniform float warp,gl,tm;
layout(location=0)in vec3 p;layout(location=1)in vec2 t;layout(location=2)in vec3 c;out vec2 uv;out vec3 col,wp;
void main(){vec3 C=vec3(-40,0,-35),w=(m*vec4(p,1.)).xyz,r=w-C;
 float n=(1.-smoothstep(6.,22.,length(r.xz)))*smoothstep(1.5,5.,length(w.xz-eye.xz));
 if(n>0.){float f=warp*n,a=sin(tm*.8)*1.1*f,u=sin(r.y*.8+r.x*.35),v=cos(r.z*.5+r.y*.45);
  r.x=r.x*cos(a)-u*3.*sin(a);r.z=r.z*cos(a*1.3)-v*3.*sin(a*1.3);
  float q=f*sin(tm*.6+r.y*.4)*.9;r.xz=mat2(cos(q),sin(q),-sin(q),cos(q))*r.xz;
  float g=gl*n;r+=g*.45*sin(dot(w,vec3(2.9,2.1,2.6))+tm*7.)*normalize(r+.01);
  r.x+=g*.9*step(.75,fract(sin(floor(w.y*3.)+floor(tm*9.))*437.5))*sin(tm*31.);w=C+r;}
 uv=t;col=c;wp=w;gl_Position=vp*vec4(w,1.);})";
static const char*FS=R"(#version 300 es
precision highp float;uniform sampler2D s;uniform vec3 eye,tint,sky;uniform float fog,flash,fade,lit,warp,gl,tm;
in vec2 uv;in vec3 col,wp;out vec4 o;
float h(vec2 p){return fract(sin(dot(p,vec2(12.99,78.23)))*43758.5);}
float nz(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h(i),h(i+vec2(1,0)),f.x),mix(h(i+vec2(0,1)),h(i+1.),f.x),f.y);}
void main(){vec4 t=texture(s,uv);if(t.a<.5)discard;vec3 c=t.rgb*col*tint;
 if(lit>0.){vec3 n=normalize(cross(dFdx(wp),dFdy(wp)));c*=.55+1.1*max(dot(n,normalize(vec3(.4,.8,.3))),0.);
  if(n.y>.9&&wp.y<.05)c*=.4+.8*nz(wp.xz*1.7)+.6*nz(wp.xz*.23);}
 float near=1.-smoothstep(4.,22.,length(wp.xz-vec2(-40,-35)));
 c=mix(c,c.brg*1.5,near*gl*step(.55,nz(vec2(wp.y*2.+floor(tm*6.),0.))));
 c=mix(c,c*(1.+.8*sin(vec3(0,2.1,4.2)+wp.y+tm*1.5)),near*warp);
 c=mix(sky,c,exp(-pow(length(wp-eye)*fog,2.)));
 o=vec4(mix(mix(c,vec3(1),flash),vec3(0),fade),1.);})";

static bool running=false,quit=false;

void android_main(android_app*app){
 JNIEnv*env;app->activity->vm->AttachCurrentThread(&env,nullptr);
 PFN_xrInitializeLoaderKHR initLoader=nullptr;
 CHECK(xrGetInstanceProcAddr(XR_NULL_HANDLE,"xrInitializeLoaderKHR",(PFN_xrVoidFunction*)&initLoader));
 XrLoaderInitInfoAndroidKHR li{XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR};li.applicationVM=app->activity->vm;li.applicationContext=app->activity->clazz;
 CHECK(initLoader((XrLoaderInitInfoBaseHeaderKHR*)&li));
 const char*ext[]={XR_KHR_ANDROID_CREATE_INSTANCE_EXTENSION_NAME,XR_KHR_OPENGL_ES_ENABLE_EXTENSION_NAME};
 XrInstanceCreateInfoAndroidKHR ai{XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR};ai.applicationVM=app->activity->vm;ai.applicationActivity=app->activity->clazz;
 XrInstanceCreateInfo ic{XR_TYPE_INSTANCE_CREATE_INFO};ic.next=&ai;ic.enabledExtensionCount=2;ic.enabledExtensionNames=ext;
 strcpy(ic.applicationInfo.applicationName,"Kawaii Manor");ic.applicationInfo.apiVersion=XR_API_VERSION_1_0;
 XrInstance inst;CHECK(xrCreateInstance(&ic,&inst));
 XrSystemGetInfo sg{XR_TYPE_SYSTEM_GET_INFO};sg.formFactor=XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;XrSystemId sys;CHECK(xrGetSystem(inst,&sg,&sys));
 PFN_xrGetOpenGLESGraphicsRequirementsKHR req=nullptr;
 CHECK(xrGetInstanceProcAddr(inst,"xrGetOpenGLESGraphicsRequirementsKHR",(PFN_xrVoidFunction*)&req));
 XrGraphicsRequirementsOpenGLESKHR gr{XR_TYPE_GRAPHICS_REQUIREMENTS_OPENGL_ES_KHR};CHECK(req(inst,sys,&gr));

 EGLDisplay dpy=eglGetDisplay(EGL_DEFAULT_DISPLAY);eglInitialize(dpy,nullptr,nullptr);
 const EGLint ca[]={EGL_RENDERABLE_TYPE,0x40,EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_NONE};
 EGLConfig cfg;EGLint num;eglChooseConfig(dpy,ca,&cfg,1,&num);
 const EGLint xa[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE},pa[]={EGL_WIDTH,16,EGL_HEIGHT,16,EGL_NONE};
 EGLContext ctx=eglCreateContext(dpy,cfg,EGL_NO_CONTEXT,xa);EGLSurface surf=eglCreatePbufferSurface(dpy,cfg,pa);eglMakeCurrent(dpy,surf,surf,ctx);

 XrGraphicsBindingOpenGLESAndroidKHR gb{XR_TYPE_GRAPHICS_BINDING_OPENGL_ES_ANDROID_KHR};gb.display=dpy;gb.config=cfg;gb.context=ctx;
 XrSessionCreateInfo si{XR_TYPE_SESSION_CREATE_INFO};si.next=&gb;si.systemId=sys;XrSession ses;CHECK(xrCreateSession(inst,&si,&ses));
 XrReferenceSpaceCreateInfo rs{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};rs.referenceSpaceType=XR_REFERENCE_SPACE_TYPE_LOCAL;rs.poseInReferenceSpace.orientation.w=1;
 XrSpace local;CHECK(xrCreateReferenceSpace(ses,&rs,&local));

 XrActionSetCreateInfo as{XR_TYPE_ACTION_SET_CREATE_INFO};strcpy(as.actionSetName,"play");strcpy(as.localizedActionSetName,"Play");
 XrActionSet set;CHECK(xrCreateActionSet(inst,&as,&set));
 XrPath hp[2],gp[2],prof;xrStringToPath(inst,"/user/hand/left",&hp[0]);xrStringToPath(inst,"/user/hand/right",&hp[1]);
 xrStringToPath(inst,"/user/hand/left/input/grip/pose",&gp[0]);xrStringToPath(inst,"/user/hand/right/input/grip/pose",&gp[1]);
 XrActionCreateInfo ac{XR_TYPE_ACTION_CREATE_INFO};strcpy(ac.actionName,"hand");strcpy(ac.localizedActionName,"Hand");ac.actionType=XR_ACTION_TYPE_POSE_INPUT;ac.countSubactionPaths=2;ac.subactionPaths=hp;
 XrAction act;CHECK(xrCreateAction(set,&ac,&act));
 auto mk=[&](const char*name,XrActionType type){XrActionCreateInfo c{XR_TYPE_ACTION_CREATE_INFO};strcpy(c.actionName,name);strcpy(c.localizedActionName,name);c.actionType=type;c.countSubactionPaths=2;c.subactionPaths=hp;XrAction a;CHECK(xrCreateAction(set,&c,&a));return a;};
 XrAction stickA=mk("stick",XR_ACTION_TYPE_VECTOR2F_INPUT),gripA=mk("squeeze",XR_ACTION_TYPE_FLOAT_INPUT),trigA=mk("trigger",XR_ACTION_TYPE_FLOAT_INPUT);
 std::vector<XrActionSuggestedBinding> sb={{act,gp[0]},{act,gp[1]}};
 const char*in[3]={"thumbstick","squeeze/value","trigger/value"};XrAction ia[3]={stickA,gripA,trigA};
 for(int a=0;a<3;a++)for(int h=0;h<2;h++){char b[80];snprintf(b,80,"/user/hand/%s/input/%s",h?"right":"left",in[a]);XrPath path;xrStringToPath(inst,b,&path);sb.push_back({ia[a],path});}
 xrStringToPath(inst,"/interaction_profiles/oculus/touch_controller",&prof);
 XrInteractionProfileSuggestedBinding ps{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};ps.interactionProfile=prof;ps.countSuggestedBindings=(uint32_t)sb.size();ps.suggestedBindings=sb.data();
 CHECK(xrSuggestInteractionProfileBindings(inst,&ps));
 XrSessionActionSetsAttachInfo at{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};at.countActionSets=1;at.actionSets=&set;CHECK(xrAttachSessionActionSets(ses,&at));
 XrSpace hs[2];for(int i=0;i<2;i++){XrActionSpaceCreateInfo s{XR_TYPE_ACTION_SPACE_CREATE_INFO};s.action=act;s.subactionPath=hp[i];s.poseInActionSpace.orientation.w=1;CHECK(xrCreateActionSpace(ses,&s,&hs[i]));}

 XrViewConfigurationView vc[2]={{XR_TYPE_VIEW_CONFIGURATION_VIEW},{XR_TYPE_VIEW_CONFIGURATION_VIEW}};uint32_t nv;
 CHECK(xrEnumerateViewConfigurationViews(inst,sys,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,2,&nv,vc));
 Eye eye[2];
 auto rbms=(PFNGLRENDERBUFFERSTORAGEMULTISAMPLEEXTPROC)eglGetProcAddress("glRenderbufferStorageMultisampleEXT");
 auto fbms=(PFNGLFRAMEBUFFERTEXTURE2DMULTISAMPLEEXTPROC)eglGetProcAddress("glFramebufferTexture2DMultisampleEXT");
 bool msaa=rbms&&fbms;
 for(int i=0;i<2;i++){Eye&e=eye[i];e.w=vc[i].recommendedImageRectWidth;e.h=vc[i].recommendedImageRectHeight;
  XrSwapchainCreateInfo c{XR_TYPE_SWAPCHAIN_CREATE_INFO};c.usageFlags=XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT;c.format=GL_SRGB8_ALPHA8;c.sampleCount=c.faceCount=c.arraySize=c.mipCount=1;c.width=e.w;c.height=e.h;
  CHECK(xrCreateSwapchain(ses,&c,&e.sc));uint32_t n;CHECK(xrEnumerateSwapchainImages(e.sc,0,&n,nullptr));e.img.assign(n,{XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR});
  CHECK(xrEnumerateSwapchainImages(e.sc,n,&n,(XrSwapchainImageBaseHeader*)e.img.data()));
  glGenRenderbuffers(1,&e.depth);glBindRenderbuffer(GL_RENDERBUFFER,e.depth);if(msaa)rbms(GL_RENDERBUFFER,4,GL_DEPTH_COMPONENT24,e.w,e.h);else glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,e.w,e.h);}
 GLuint fbo,prog=glCreateProgram();glGenFramebuffers(1,&fbo);
 for(int i=0;i<2;i++){GLuint s=glCreateShader(i?GL_FRAGMENT_SHADER:GL_VERTEX_SHADER);glShaderSource(s,1,i?&FS:&VS,nullptr);glCompileShader(s);GLint ok;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);if(!ok){char log[1024];glGetShaderInfoLog(s,1024,nullptr,log);__android_log_print(ANDROID_LOG_ERROR,"manor","shader: %s",log);abort();}glAttachShader(prog,s);}
 glLinkProgram(prog);
 auto U=[&](const char*n){return glGetUniformLocation(prog,n);};
 GLint uvp=U("vp"),um=U("m"),ueye=U("eye"),utint=U("tint"),usky=U("sky"),uf=U("fog"),ufl=U("flash"),ufade=U("fade"),ulit=U("lit"),uw=U("warp"),ug=U("gl"),utm=U("tm");

 // assets
 AAsset*asset=AAssetManager_open(app->activity->assetManager,"scene.z",AASSET_MODE_BUFFER);if(!asset)abort();
 const unsigned char*z=(const unsigned char*)AAsset_getBuffer(asset);uint32_t rawSize;memcpy(&rawSize,z,4);
 std::vector<unsigned char> raw(rawSize);uLongf got=rawSize;
 if(uncompress(raw.data(),&got,z+4,AAsset_getLength(asset)-4)!=Z_OK)abort();
 const char*p=(const char*)raw.data();
 auto rd=[&](void*d,size_t n){memcpy(d,p,n);p+=n;};
 int nt;rd(&nt,4);std::vector<GLuint> tex(nt);glGenTextures(nt,tex.data());
 for(int i=0;i<nt;i++){int w,h;rd(&w,4);rd(&h,4);glBindTexture(GL_TEXTURE_2D,tex[i]);
  glTexImage2D(GL_TEXTURE_2D,0,GL_SRGB8_ALPHA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,p);p+=(size_t)w*h*4;
  glGenerateMipmap(GL_TEXTURE_2D);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_MIRRORED_REPEAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);}
 int nm;rd(&nm,4);std::vector<Mesh> ms(nm);
 for(auto&m:ms){rd(&m.tex,4);rd(&m.group,4);rd(&m.n,4);rd(m.p,40);m.data=p;m.vao=0;p+=(size_t)m.n*32;}
 int ntree;rd(&ntree,4);std::vector<V> trees(ntree);rd(trees.data(),ntree*12); // x, z, scale
 Mesh*by[13]={};for(auto&m:ms)by[m.group]=&m;
 int uploaded=0;
 auto upload=[&](Mesh&m){GLuint b;glGenVertexArrays(1,&m.vao);glBindVertexArray(m.vao);glGenBuffers(1,&b);glBindBuffer(GL_ARRAY_BUFFER,b);
  glBufferData(GL_ARRAY_BUFFER,(size_t)m.n*32,m.data,GL_STATIC_DRAW);
  const int size[3]={3,2,3},off[3]={0,12,20};for(int a=0;a<3;a++){glEnableVertexAttribArray(a);glVertexAttribPointer(a,size[a],GL_FLOAT,GL_FALSE,32,(void*)(intptr_t)off[a]);}uploaded++;};
 auto isIntro=[](int g){return g==0||g==2||g==3;};
 for(auto&m:ms)if(isIntro(m.group)||m.group==5)upload(m);

 bool playing=false,handOk[2]={},had[2]={},focused=false,turned=false,fading=false;
 float t=0,prg=0,flash=0,fade=0,yaw=0;V rig={0,0,25},stickV={},armV={},prev[2]={},hand[2]={};XrTime last=0;
 Illusion ill;static Audio audio;audio.start();
 while(!app->destroyRequested){
  int ev;android_poll_source*src;
  while(ALooper_pollOnce(running?0:50,nullptr,&ev,(void**)&src)>=0){if(src)src->process(app,src);if(app->destroyRequested)break;}
  XrEventDataBuffer e{XR_TYPE_EVENT_DATA_BUFFER};
  while(xrPollEvent(inst,&e)==XR_SUCCESS){
   if(e.type==XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED){auto st=((XrEventDataSessionStateChanged*)&e)->state;focused=st==XR_SESSION_STATE_FOCUSED;if(!focused){audio.heat=0;audio.glitch=0;}
    if(st==XR_SESSION_STATE_READY){XrSessionBeginInfo b{XR_TYPE_SESSION_BEGIN_INFO};b.primaryViewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;CHECK(xrBeginSession(ses,&b));running=true;}
    if(st==XR_SESSION_STATE_STOPPING){CHECK(xrEndSession(ses));running=false;}
    if((st==XR_SESSION_STATE_EXITING||st==XR_SESSION_STATE_LOSS_PENDING)&&!quit){quit=true;ANativeActivity_finish(app->activity);}}
   e={XR_TYPE_EVENT_DATA_BUFFER};}
  if(!running||app->destroyRequested)continue;
  XrFrameState fs{XR_TYPE_FRAME_STATE};CHECK(xrWaitFrame(ses,nullptr,&fs));CHECK(xrBeginFrame(ses,nullptr));
  XrCompositionLayerProjectionView pv[2]={{XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW},{XR_TYPE_COMPOSITION_LAYER_PROJECTION_VIEW}};
  bool drawn=false;
  if(fs.shouldRender){
   float dt=last?std::min((fs.predictedDisplayTime-last)*1e-9f,.05f):.013f;last=fs.predictedDisplayTime;if(dt<=0)dt=.001f;t+=dt;
   XrActiveActionSet aa{set,XR_NULL_PATH};XrActionsSyncInfo sy{XR_TYPE_ACTIONS_SYNC_INFO};sy.countActiveActionSets=1;sy.activeActionSets=&aa;xrSyncActions(ses,&sy);
   for(int i=0;i<2;i++){XrSpaceLocation l{XR_TYPE_SPACE_LOCATION};handOk[i]=XR_SUCCEEDED(xrLocateSpace(hs[i],local,fs.predictedDisplayTime,&l))&&(l.locationFlags&XR_SPACE_LOCATION_POSITION_VALID_BIT);
    if(handOk[i])hand[i]={l.pose.position.x,l.pose.position.y,l.pose.position.z};}
   XrViewLocateInfo vl{XR_TYPE_VIEW_LOCATE_INFO};vl.viewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;vl.displayTime=fs.predictedDisplayTime;vl.space=local;
   XrViewState vs{XR_TYPE_VIEW_STATE};XrView views[2]={{XR_TYPE_VIEW},{XR_TYPE_VIEW}};CHECK(xrLocateViews(ses,&vl,&vs,2,&nv,views));
   XrVector3f a0=views[0].pose.position,a1=views[1].pose.position;V hl={(a0.x+a1.x)/2,(a0.y+a1.y)/2,(a0.z+a1.z)/2};
   XrQuaternionf q=views[0].pose.orientation;
   V fwd=norm(rotY({-2*(q.x*q.z+q.w*q.y),0,-(1-2*(q.x*q.x+q.y*q.y))},yaw)),right={-fwd.z,0,fwd.x};
   const V up={0,1.65f,0};
   if(!playing){
    for(auto&m:ms)if(!m.vao){upload(m);break;}
    float want=std::min((float)uploaded/nm,t/6);prg=std::min(want,prg+dt/3);
    if(prg>=1){playing=true;flash=1;}
   }else{
    flash=std::max(0.f,flash-dt/1.2f);
    XrVector2f stick[2]={};float grip[2]={},trig[2]={};
    for(int i=0;i<2;i++){XrActionStateGetInfo gi{XR_TYPE_ACTION_STATE_GET_INFO};gi.subactionPath=hp[i];
     XrActionStateVector2f v{XR_TYPE_ACTION_STATE_VECTOR2F};gi.action=stickA;if(XR_SUCCEEDED(xrGetActionStateVector2f(ses,&gi,&v))&&v.isActive)stick[i]=v.currentState;
     XrActionStateFloat f{XR_TYPE_ACTION_STATE_FLOAT};gi.action=gripA;if(XR_SUCCEEDED(xrGetActionStateFloat(ses,&gi,&f))&&f.isActive)grip[i]=f.currentState;
     gi.action=trigA;f={XR_TYPE_ACTION_STATE_FLOAT};if(XR_SUCCEEDED(xrGetActionStateFloat(ses,&gi,&f))&&f.isActive)trig[i]=f.currentState;}
    // right stick: 45 degree snap turn around your head
    if(!turned&&fabsf(stick[1].x)>.7f){V a=rotY(hl,yaw);yaw+=stick[1].x>0?-.7853982f:.7853982f;V b=rotY(hl,yaw);rig.x+=a.x-b.x;rig.z+=a.z-b.z;turned=true;}
    if(fabsf(stick[1].x)<.3f)turned=false;
    // left stick: walk (6 m/s), hold left trigger to sprint (12 m/s)
    float sx=stick[0].x,sy=stick[0].y;if(hypotf(sx,sy)<.15f)sx=sy=0;
    V target=(fwd*sy+right*sx)*(trig[0]>.5f?12.f:6.f);stickV=stickV+(target-stickV)*std::min(1.f,dt*12);
    // arms: hold grip (or reach low) and pull the world toward you
    V pull={};int n=0;
    for(int i=0;i<2;i++){
     if(handOk[i]&&had[i]&&(grip[i]>.5f||hand[i].y+1.65f<.6f)){pull=pull-rotY(hand[i]-prev[i],yaw);n++;}
     had[i]=handOk[i];prev[i]=hand[i];}
    pull.y=0;V want=n?pull*(2.2f/(n*dt)):V{};
    if(len(want)>.3f){armV=armV+(want-armV)*std::min(1.f,dt*14);if(len(armV)>12)armV=norm(armV)*12;}else armV=armV*expf(-3*dt);
    rig=rig+(stickV+armV)*dt;
    // solid tree trunks and map edge
    V off=rotY(hl,yaw);
    auto solid=[&](float x,float z){float dx=rig.x+off.x-x,dz=rig.z+off.z-z,d=hypotf(dx,dz);if(d<.8f&&d>.001f){rig.x+=dx*(.8f-d)/d;rig.z+=dz*(.8f-d)/d;}};
    for(auto&tree:trees)solid(tree.x,tree.y);
    solid(ill.X,ill.Z);
    rig.x=std::min(110.f,std::max(-110.f,rig.x));rig.z=std::min(110.f,std::max(-110.f,rig.z));
    // the door is now a shortcut near the hidden tree (it no longer closes the game)
    if(!fading&&hypotf(rig.x+off.x-6,rig.z+off.z-17)<1.1f)fading=true;
    if(fading){fade+=dt*2;if(fade>=1){fade=1;fading=false;yaw=0;rig={ill.X-hl.x,0,ill.Z+22-hl.z};stickV=armV=V{};}}
    else fade=std::max(0.f,fade-dt*1.5f);
   }
   V base=playing?rig+up:up;float turn=playing?yaw:0;
   V head=base+rotY(hl,turn);
   if(playing){ill.update(head.x,head.z,dt,t);
    audio.heat=focused?ill.heat:0;audio.glitch=focused?ill.glitch:0;
    audio.pan=dot(right,norm(V{ill.X-head.x,0,ill.Z-head.z}));}
   if(vs.viewStateFlags&XR_VIEW_STATE_ORIENTATION_VALID_BIT){drawn=true;
    for(int i=0;i<2;i++){Eye&ey=eye[i];uint32_t idx;CHECK(xrAcquireSwapchainImage(ey.sc,nullptr,&idx));
     XrSwapchainImageWaitInfo wi{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};wi.timeout=XR_INFINITE_DURATION;CHECK(xrWaitSwapchainImage(ey.sc,&wi));
     glBindFramebuffer(GL_FRAMEBUFFER,fbo);
     if(msaa)fbms(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,ey.img[idx].image,0,4);else glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,ey.img[idx].image,0);
     glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,ey.depth);
     glViewport(0,0,ey.w,ey.h);glEnable(GL_DEPTH_TEST);
     V sky=playing?V{.22f,.09f,.24f}:V{.041f,.018f,.058f};
     glClearColor(sky.x+flash-fade,sky.y+flash-fade,sky.z+flash-fade,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
     XrVector3f ep=views[i].pose.position;V cam=base+rotY({ep.x,ep.y,ep.z},turn);
     M vp=proj(views[i].fov)*view(views[i].pose.orientation,ep.x,ep.y,ep.z)*rot(1,-turn)*tr(-base.x,-base.y,-base.z);
     glUseProgram(prog);glUniformMatrix4fv(uvp,1,GL_FALSE,vp.m);glUniform3f(ueye,cam.x,cam.y,cam.z);glUniform3f(usky,sky.x,sky.y,sky.z);
     glUniform1f(uf,playing?.014f:0);glUniform1f(ufl,flash);glUniform1f(ufade,fade);
     glUniform1f(uw,playing?ill.warp:0);glUniform1f(ug,playing?ill.glitch:0);glUniform1f(utm,ill.fxTime);
     auto draw=[&](Mesh&m,const M&model,float lit,V tint){if(!m.vao)return;glBindTexture(GL_TEXTURE_2D,tex[m.tex]);glBindVertexArray(m.vao);
      glUniformMatrix4fv(um,1,GL_FALSE,model.m);glUniform1f(ulit,lit);glUniform3f(utint,tint.x,tint.y,tint.z);glDrawArrays(GL_TRIANGLES,0,m.n);};
     const V white={1,1,1};
     for(auto&m:ms){
      if(m.group==5||m.group>=8||isIntro(m.group)==playing)continue;
      if(m.group==2){float k=std::min(1.f,std::max(0.f,(prg-m.p[9])/.65f));k=k*k*(3-2*k);float q=1-k;
       draw(m,tr(m.p[3]+(m.p[0]-m.p[3])*k,m.p[4]+(m.p[1]-m.p[4])*k+sinf(t*3+m.p[9]*20)*.04f*q,m.p[5]+(m.p[2]-m.p[5])*k)*rot(0,m.p[6]*q)*rot(1,m.p[7]*q)*rot(2,m.p[8]*q),0,white);}
      else if(m.group==3)draw(m,tr(-.6f,.86f,-1.995f)*scl(std::max(prg,.001f),1,1),0,white);
      else if(m.group==6)draw(m,tr(0,sinf(t*.2f)*.4f,0),0,white);
      else draw(m,ident(),playing?1:0,white);
     }
     if(playing){
      auto photo=[&](float x,float z,float h){draw(*by[9],tr(x,-.2f,z)*rot(1,atan2f(cam.x-x,cam.z-z))*scl(h*.75f,h,1),0,white);};
      for(auto&tree:trees){
       if(hypotf(tree.x-cam.x,tree.y-cam.z)>100)continue;
       if(ill.reveal>.01f&&hypotf(tree.x-ill.X,tree.y-ill.Z)<22)photo(tree.x,tree.y,5.5f*tree.z*ill.reveal);
       else draw(*by[8],tr(tree.x,-.2f,tree.y)*rot(1,tree.x)*scl(tree.z,tree.z,tree.z),1,white);}
      if(ill.reveal>.01f)photo(ill.X,ill.Z,4.5f*ill.reveal);
      else{float k=1+.35f*sinf(t*2);draw(*by[8],tr(ill.X,-.2f,ill.Z)*scl(1.5f,1.5f,1.5f),1,{1+k,.8f,1+k});}
      draw(*by[10],tr(6,0,17),1,white);
      // rigged arms (two-bone IK) and a body that sits behind your view
      for(int h=0;h<2;h++){if(!handOk[h])continue;
       V hd=base+rotY(hand[h],turn),sh=head+right*(h?.2f:-.2f)+V{0,-.25f,0}-fwd*.1f,d=hd-sh,dn=norm(d);
       float l=len(d),bone=std::max(.34f,l*.51f);
       V pole=right*(h?.6f:-.6f)+V{0,-1,0}-fwd*.4f;pole=norm(pole-dn*dot(pole,dn));
       V el=sh+d*.5f+pole*sqrtf(std::max(0.f,bone*bone-l*l/4));
       draw(*by[11],seg(sh,el,.05f),1,white);draw(*by[11],seg(el,hd,.04f),1,white);
       draw(*by[5],tr(hd.x,hd.y,hd.z)*scl(1.3f,1.3f,1.3f),1,white);}
      V chest=head-fwd*.24f+V{0,-.38f,0};draw(*by[11],seg(chest,chest+V{0,-.35f,0},.13f),1,white);
      if(ill.warp>.02f)Illusion::penteract(ill.fxTime,[&](const float*a,const float*b){V c={ill.X,4.5f,ill.Z};
       draw(*by[12],seg(c+V{a[0],a[1],a[2]}*ill.warp,c+V{b[0],b[1],b[2]}*ill.warp,.035f),0,white);});
      if(ill.glitch>.02f)for(int b=0;b<40;b++){float a=b*2.399f,r=1.5f+(b%7)*.7f,y=fmodf(ill.fxTime*(.5f+(b%5)*.2f)+b*.37f,5),k=ill.glitch*(2+b%4);
       draw(*by[5],tr(ill.X+cosf(a)*r,y,ill.Z+sinf(a)*r)*scl(k,k,k),1,{.4f,1.5f,2});}
     }
     CHECK(xrReleaseSwapchainImage(ey.sc,nullptr));
     pv[i].pose=views[i].pose;pv[i].fov=views[i].fov;pv[i].subImage.swapchain=ey.sc;pv[i].subImage.imageRect.extent={ey.w,ey.h};
    }
   }
  }
  XrCompositionLayerProjection layer{XR_TYPE_COMPOSITION_LAYER_PROJECTION};layer.space=local;layer.viewCount=2;layer.views=pv;
  const XrCompositionLayerBaseHeader*layers[]={(XrCompositionLayerBaseHeader*)&layer};
  XrFrameEndInfo fe{XR_TYPE_FRAME_END_INFO};fe.displayTime=fs.predictedDisplayTime;fe.environmentBlendMode=XR_ENVIRONMENT_BLEND_MODE_OPAQUE;fe.layerCount=drawn?1:0;fe.layers=layers;
  CHECK(xrEndFrame(ses,&fe));
 }
 audio.stop();AAsset_close(asset);xrDestroySession(ses);xrDestroyInstance(inst);eglDestroyContext(dpy,ctx);eglDestroySurface(dpy,surf);
 running=quit=false;app->activity->vm->DetachCurrentThread();
}
