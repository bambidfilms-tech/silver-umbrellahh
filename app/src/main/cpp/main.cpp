#include <android_native_app_glue.h>
#include <android/asset_manager.h>
#include <android/log.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>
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

struct Mesh{int tex,group,n;float p[10];const char*data;GLuint vao;};
struct Eye{XrSwapchain sc;int w,h;std::vector<XrSwapchainImageOpenGLESKHR> img;GLuint depth;};

static const char*VS="#version 300 es\nuniform mat4 mvp;layout(location=0)in vec3 p;layout(location=1)in vec2 t;layout(location=2)in vec3 c;out vec2 uv;out vec3 col;out float d;void main(){uv=t;col=c;gl_Position=mvp*vec4(p,1.);d=gl_Position.w;}";
static const char*FS="#version 300 es\nprecision highp float;uniform sampler2D s;uniform float fog,flash;in vec2 uv;in vec3 col;in float d;out vec4 o;void main(){vec4 t=texture(s,uv);if(t.a<.5)discard;float f=exp(-pow(d*fog,2.));vec3 c=mix(vec3(.48,.25,.39),t.rgb*col,f);o=vec4(mix(c,vec3(.041,.018,.058),flash),1.);}";

#include "mansion.h"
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
 XrAction grip;ac.actionType=XR_ACTION_TYPE_FLOAT_INPUT;strcpy(ac.actionName,"grip");strcpy(ac.localizedActionName,"Grip");CHECK(xrCreateAction(set,&ac,&grip));
 XrAction move;ac.actionType=XR_ACTION_TYPE_VECTOR2F_INPUT;strcpy(ac.actionName,"move");strcpy(ac.localizedActionName,"Move");CHECK(xrCreateAction(set,&ac,&move));
 XrPath sq[2];xrStringToPath(inst,"/user/hand/left/input/squeeze/value",&sq[0]);xrStringToPath(inst,"/user/hand/right/input/squeeze/value",&sq[1]);
 XrPath stick;xrStringToPath(inst,"/user/hand/left/input/thumbstick",&stick);
 XrActionSuggestedBinding sb[5]={{act,gp[0]},{act,gp[1]},{grip,sq[0]},{grip,sq[1]},{move,stick}};
 xrStringToPath(inst,"/interaction_profiles/oculus/touch_controller",&prof);
 XrInteractionProfileSuggestedBinding ps{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};ps.interactionProfile=prof;ps.countSuggestedBindings=5;ps.suggestedBindings=sb;
 CHECK(xrSuggestInteractionProfileBindings(inst,&ps));
 XrSessionActionSetsAttachInfo at{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};at.countActionSets=1;at.actionSets=&set;CHECK(xrAttachSessionActionSets(ses,&at));
 XrSpace hs[2];for(int i=0;i<2;i++){XrActionSpaceCreateInfo s{XR_TYPE_ACTION_SPACE_CREATE_INFO};s.action=act;s.subactionPath=hp[i];s.poseInActionSpace.orientation.w=1;CHECK(xrCreateActionSpace(ses,&s,&hs[i]));}

 XrViewConfigurationView vc[2]={{XR_TYPE_VIEW_CONFIGURATION_VIEW},{XR_TYPE_VIEW_CONFIGURATION_VIEW}};uint32_t nv;
 CHECK(xrEnumerateViewConfigurationViews(inst,sys,XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,2,&nv,vc));
 const char*glx=(const char*)glGetString(GL_EXTENSIONS);bool msaa=glx&&strstr(glx,"GL_EXT_multisampled_render_to_texture");
 auto fbMS=(PFNGLFRAMEBUFFERTEXTURE2DMULTISAMPLEEXTPROC)eglGetProcAddress("glFramebufferTexture2DMultisampleEXT");
 auto rbMS=(PFNGLRENDERBUFFERSTORAGEMULTISAMPLEEXTPROC)eglGetProcAddress("glRenderbufferStorageMultisampleEXT");
 Eye eye[2];
 for(int i=0;i<2;i++){Eye&e=eye[i];e.w=vc[i].recommendedImageRectWidth;e.h=vc[i].recommendedImageRectHeight;
  XrSwapchainCreateInfo c{XR_TYPE_SWAPCHAIN_CREATE_INFO};c.usageFlags=XR_SWAPCHAIN_USAGE_COLOR_ATTACHMENT_BIT;c.format=GL_SRGB8_ALPHA8;c.sampleCount=c.faceCount=c.arraySize=c.mipCount=1;c.width=e.w;c.height=e.h;
  CHECK(xrCreateSwapchain(ses,&c,&e.sc));uint32_t n;CHECK(xrEnumerateSwapchainImages(e.sc,0,&n,nullptr));e.img.assign(n,{XR_TYPE_SWAPCHAIN_IMAGE_OPENGL_ES_KHR});
  CHECK(xrEnumerateSwapchainImages(e.sc,n,&n,(XrSwapchainImageBaseHeader*)e.img.data()));
  glGenRenderbuffers(1,&e.depth);glBindRenderbuffer(GL_RENDERBUFFER,e.depth);if(msaa)rbMS(GL_RENDERBUFFER,4,GL_DEPTH_COMPONENT24,e.w,e.h);else glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,e.w,e.h);}
 GLuint fbo,prog=glCreateProgram();glGenFramebuffers(1,&fbo);
 for(int i=0;i<2;i++){GLuint s=glCreateShader(i?GL_FRAGMENT_SHADER:GL_VERTEX_SHADER);glShaderSource(s,1,i?&FS:&VS,nullptr);glCompileShader(s);glAttachShader(prog,s);}
 glLinkProgram(prog);GLint um=glGetUniformLocation(prog,"mvp"),uf=glGetUniformLocation(prog,"fog"),ufl=glGetUniformLocation(prog,"flash");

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
 std::vector<std::vector<char>> big(nt);std::vector<Mesh> batched;
 for(auto&m:ms){if(m.group==1)big[m.tex].insert(big[m.tex].end(),m.data,m.data+(size_t)m.n*32);else batched.push_back(m);}
 for(int i=0;i<nt;i++)if(!big[i].empty())batched.push_back({i,1,(int)(big[i].size()/32),{},big[i].data(),0});
 ms.swap(batched);nm=(int)ms.size();
 int uploaded=0;
 auto upload=[&](Mesh&m){GLuint b;glGenVertexArrays(1,&m.vao);glBindVertexArray(m.vao);glGenBuffers(1,&b);glBindBuffer(GL_ARRAY_BUFFER,b);
  glBufferData(GL_ARRAY_BUFFER,(size_t)m.n*32,m.data,GL_STATIC_DRAW);
  const int size[3]={3,2,3},off[3]={0,12,20};for(int a=0;a<3;a++){glEnableVertexAttribArray(a);glVertexAttribPointer(a,size[a],GL_FLOAT,GL_FALSE,32,(void*)(intptr_t)off[a]);}uploaded++;};
 auto isIntro=[](int g){return g==0||g==2||g==3;};
 for(auto&m:ms)if(isIntro(m.group)||m.group==5)upload(m);

 Extra ex;ex.init(app);
 bool playing=false,handOk[2]={},had[2]={};float t=0,prg=0,flash=0,confettiAge=0,rig[3]={0,.1f,25},vel[3]={},prev[2][3]={},hand[2][3]={},moveYaw=0;XrTime last=0;
 if(ex.mode){rig[0]=0;rig[1]=0;rig[2]=4;}
 while(!app->destroyRequested){
  int ev;android_poll_source*src;
  while(ALooper_pollOnce(running?0:50,nullptr,&ev,(void**)&src)>=0){if(src)src->process(app,src);if(app->destroyRequested)break;}
  XrEventDataBuffer e{XR_TYPE_EVENT_DATA_BUFFER};
  while(xrPollEvent(inst,&e)==XR_SUCCESS){
   if(e.type==XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED){auto st=((XrEventDataSessionStateChanged*)&e)->state;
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
  XrViewLocateInfo vl{XR_TYPE_VIEW_LOCATE_INFO};vl.viewConfigurationType=XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;vl.displayTime=fs.predictedDisplayTime;vl.space=local;
  XrViewState vs{XR_TYPE_VIEW_STATE};XrView views[2]={{XR_TYPE_VIEW},{XR_TYPE_VIEW}};CHECK(xrLocateViews(ses,&vl,&vs,2,&nv,views));
  XrQuaternionf head=views[0].pose.orientation;moveYaw=atan2f(2*(head.x*head.z+head.w*head.y),1-2*(head.x*head.x+head.y*head.y));
   for(int i=0;i<2;i++){XrSpaceLocation l{XR_TYPE_SPACE_LOCATION};handOk[i]=XR_SUCCEEDED(xrLocateSpace(hs[i],local,fs.predictedDisplayTime,&l))&&(l.locationFlags&XR_SPACE_LOCATION_POSITION_VALID_BIT);
    if(handOk[i]){hand[i][0]=l.pose.position.x;hand[i][1]=l.pose.position.y;hand[i][2]=l.pose.position.z;}}
   if(!playing){
    for(auto&m:ms)if(!m.vao){upload(m);break;}
    float want=std::min((float)uploaded/nm,std::min(1.f,t/5.2f));prg=std::min(want,prg+dt/2.4f);
    if(prg>=1){playing=true;flash=1;confettiAge=.001f;}
   }else{
    if(confettiAge>0){confettiAge+=dt;if(confettiAge>3.2f)confettiAge=0;}
    flash=std::max(0.f,flash-dt/1.2f);
    float mv[2]={};int held=0;
    for(int i=0;i<2;i++){XrActionStateGetInfo gi{XR_TYPE_ACTION_STATE_GET_INFO};gi.action=grip;gi.subactionPath=hp[i];XrActionStateFloat g{XR_TYPE_ACTION_STATE_FLOAT};xrGetActionStateFloat(ses,&gi,&g);
     bool on=handOk[i]&&g.isActive&&g.currentState>.5f;if(on&&had[i]){mv[0]+=(prev[i][0]-hand[i][0])/dt;mv[1]+=(prev[i][2]-hand[i][2])/dt;held++;}had[i]=on;memcpy(prev[i],hand[i],12);}
    if(held){vel[0]=mv[0]*1.5f/held;vel[2]=mv[1]*1.5f/held;}
    float sp=hypotf(vel[0],vel[2]);
    if(sp>0){float c=std::min(sp,4.f),k=c/sp;vel[0]*=k;vel[2]*=k;rig[0]+=vel[0]*dt;rig[2]+=vel[2]*dt;if(!held){float f=std::max(0.f,c-4.5f*dt)/c;vel[0]*=f;vel[2]*=f;}}
    XrActionStateGetInfo mi{XR_TYPE_ACTION_STATE_GET_INFO};mi.action=move;mi.subactionPath=hp[0];XrActionStateVector2f stickState{XR_TYPE_ACTION_STATE_VECTOR2F};xrGetActionStateVector2f(ses,&mi,&stickState);
    float sx=stickState.currentState.x,sy=stickState.currentState.y,mag=hypotf(sx,sy);
    if(stickState.isActive&&mag>.15f){if(mag>1){sx/=mag;sy/=mag;}float c=cosf(moveYaw),s=sinf(moveYaw);rig[0]+=(sx*c+sy*s)*2.8f*dt;rig[2]+=(sx*s-sy*c)*2.8f*dt;}
    rig[0]=std::max(-115.f,std::min(115.f,rig[0]));rig[2]=std::max(-115.f,std::min(115.f,rig[2]));
   }
   float base[3]={playing?rig[0]:0,(playing?rig[1]:0)+1.65f,playing?rig[2]:0};
   if(playing)ex.update(dt,ses,views,base,hand,handOk,had,rig,flash);
   if(vs.viewStateFlags&XR_VIEW_STATE_ORIENTATION_VALID_BIT){drawn=true;
    for(int i=0;i<2;i++){Eye&ey=eye[i];uint32_t idx;CHECK(xrAcquireSwapchainImage(ey.sc,nullptr,&idx));
     XrSwapchainImageWaitInfo wi{XR_TYPE_SWAPCHAIN_IMAGE_WAIT_INFO};wi.timeout=XR_INFINITE_DURATION;CHECK(xrWaitSwapchainImage(ey.sc,&wi));
     glBindFramebuffer(GL_FRAMEBUFFER,fbo);if(msaa)fbMS(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,ey.img[idx].image,0,4);else glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,ey.img[idx].image,0);
     glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,ey.depth);
     glViewport(0,0,ey.w,ey.h);glEnable(GL_DEPTH_TEST);
     float k=playing?1-flash:0;glClearColor(.041f+.439f*k,.018f+.232f*k,.058f+.332f*k,1);if(playing&&ex.mode){float w=ex.mode==2?.7f*(1-flash):.012f;glClearColor(w,w,w,1);}if(ex.black>0)glClearColor(0,0,0,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
     glUseProgram(prog);glUniform1f(uf,playing&&!ex.mode?.012f:0);glUniform1f(ufl,flash);
     XrVector3f ep=views[i].pose.position;M vp=proj(views[i].fov)*view(views[i].pose.orientation,base[0]+ep.x,base[1]+ep.y,base[2]+ep.z);
     for(auto&m:ms){
      if(!m.vao||(m.group!=5&&isIntro(m.group)==playing)||(playing&&ex.mode&&m.group!=4&&m.group!=5)||ex.black>0)continue;
      glBindTexture(GL_TEXTURE_2D,tex[m.tex]);glBindVertexArray(m.vao);
      auto draw=[&](const M&model){M mvp=vp*model;glUniformMatrix4fv(um,1,GL_FALSE,mvp.m);glDrawArrays(GL_TRIANGLES,0,m.n);};
      if(m.group==2){float k=std::min(1.f,std::max(0.f,(prg-m.p[9])/.65f));k=k*k*(3-2*k);float q=1-k;
       draw(tr(m.p[3]+(m.p[0]-m.p[3])*k,m.p[4]+(m.p[1]-m.p[4])*k+sinf(t*3+m.p[9]*20)*.04f*q,m.p[5]+(m.p[2]-m.p[5])*k)*rot(0,m.p[6]*q)*rot(1,m.p[7]*q)*rot(2,m.p[8]*q));}
      else if(m.group==3){float reveal=prg*prg*(3-2*prg);M s=ident();s.m[0]=s.m[5]=s.m[10]=std::max(reveal,.001f);draw(tr(-.6f,.86f,-1.995f)*s);}
      else if(m.group==4){
       draw(tr(base[0]+(views[0].pose.position.x+views[1].pose.position.x)/2,base[1]+ep.y,base[2]+(views[0].pose.position.z+views[1].pose.position.z)/2)*rot(1,moveYaw));
       for(auto&q:ex.net.peers)if(q.age<1&&q.p.mode==(uint32_t)ex.mode)draw(tr(q.p.head[0],q.p.head[1],q.p.head[2])*rot(1,q.p.yaw));}
      else if(m.group==5){for(int h=0;h<2;h++)if(handOk[h])draw(tr(base[0]+hand[h][0],base[1]+hand[h][1],base[2]+hand[h][2]));}
      else if(m.group==6)draw(tr(0,sinf(t*.2f)*.4f,0));
      else draw(ident());
     }
     if(playing&&ex.black<=0)ex.draw(vp,um,t);
     if(confettiAge>0&&confettiAge<3.2f&&ex.black<=0){float center[3]={base[0]+ep.x,base[1]+ep.y,base[2]+ep.z};ex.draw_confetti(vp,um,confettiAge,moveYaw,center);}
     GLenum da=GL_DEPTH_ATTACHMENT;glInvalidateFramebuffer(GL_FRAMEBUFFER,1,&da);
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
 AAsset_close(asset);xrDestroySession(ses);xrDestroyInstance(inst);eglDestroyContext(dpy,ctx);eglDestroySurface(dpy,surf);
 running=quit=false;app->activity->vm->DetachCurrentThread();
}
