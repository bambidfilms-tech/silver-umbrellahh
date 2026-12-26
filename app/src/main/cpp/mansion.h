#pragma once
// Forest door -> app exit -> pink mansion on next boot -> bathroom button -> white void.
#include <string>
#include <cstdio>
#include "net.h"
struct V{float x,y,z,u,v,r,g,b;};
static void box(std::vector<V>&o,float x,float y,float z,float w,float h,float d,float r,float g,float b){
 const int q[6][2]={{-1,-1},{1,-1},{1,1},{-1,-1},{1,1},{-1,1}};float c[3]={x,y,z},s[3]={w/2,h/2,d/2};
 for(int a=0;a<3;a++)for(int side=-1;side<=1;side+=2){int i=(a+1)%3,j=(a+2)%3;float k=a==1?1.f:a==0?.75f:.88f;
  for(auto&e:q){float p[3];p[a]=c[a]+side*s[a];p[i]=c[i]+e[0]*s[i];p[j]=c[j]+e[1]*s[j];o.push_back({p[0],p[1],p[2],0,0,r*k,g*k,b*k});}}}
static void card(std::vector<V>&o,float x,float y,float z,float w,float h,float r,float g,float b){
 const int q[6][2]={{0,0},{1,0},{1,1},{0,0},{1,1},{0,1}};
 for(auto&e:q)o.push_back({x+(e[0]-.5f)*w,y+(e[1]-.5f)*h,z,(float)e[0],1.f-e[1],r,g,b});}
static void disc(std::vector<V>&o,float rx,float ry,float z,float r,float g,float b){
 for(int i=0;i<16;i++){float a=i*.3927f,n=a+.3927f;o.push_back({0,0,z,0,0,r,g,b});o.push_back({cosf(a)*rx,sinf(a)*ry,z,0,0,r,g,b});o.push_back({cosf(n)*rx,sinf(n)*ry,z,0,0,r,g,b});}}
struct Obj{GLuint vao=0,tex=0;int n=0;};
static Obj make(const std::vector<V>&o,GLuint tex){Obj m;m.tex=tex;m.n=(int)o.size();GLuint b;glGenVertexArrays(1,&m.vao);glBindVertexArray(m.vao);glGenBuffers(1,&b);glBindBuffer(GL_ARRAY_BUFFER,b);
 glBufferData(GL_ARRAY_BUFFER,o.size()*sizeof(V),o.data(),GL_STATIC_DRAW);const int sz[3]={3,2,3},of[3]={0,12,20};
 for(int a=0;a<3;a++){glEnableVertexAttribArray(a);glVertexAttribPointer(a,sz[a],GL_FLOAT,GL_FALSE,32,(void*)(intptr_t)of[a]);}return m;}
struct Extra{
 int mode=0,target=-1;bool dead[3]={},asked=false;float leave=0,hx=0,hz=0,vx=0,vz=0,px=0,pz=4;std::string flag;
 Net net;uint32_t victim=0;float ripTime=0,black=0;Obj paw,door,room,fridge,morse,posters,eye,red,dot,mission,confetti[8];
 void init(android_app*app){
  flag=std::string(app->activity->internalDataPath)+"/kicked";if(FILE*f=fopen(flag.c_str(),"r")){mode=1;fclose(f);}
  AAsset*a=AAssetManager_open(app->activity->assetManager,"text.bin",AASSET_MODE_BUFFER);if(!a)abort();
  const char*p=(const char*)AAsset_getBuffer(a);GLuint tx[4];glGenTextures(4,tx);unsigned white=0xffffffff;
  for(int i=0;i<4;i++){int w=1,h=1;const void*d=&white;if(i){memcpy(&w,p,4);memcpy(&h,p+4,4);d=p+8;p+=8+(size_t)w*h*4;}
   glBindTexture(GL_TEXTURE_2D,tx[i]);glTexImage2D(GL_TEXTURE_2D,0,GL_SRGB8_ALPHA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,d);glGenerateMipmap(GL_TEXTURE_2D);}
  AAsset_close(a);
  net.init();std::vector<V>o,q;
  box(o,0,0,0,.09f,.09f,.09f,.7f,.4f,.4f);paw=make(o,tx[0]);o.clear();
  box(o,95,2.3f,-95,2.3f,4.4f,.2f,.002f,.001f,.003f);for(float s:{-1.3f,1.3f})box(o,95+s,2.4f,-95,.3f,4.8f,.35f,.33f,.12f,.21f);box(o,95,4.7f,-95,2.9f,.3f,.35f,.33f,.12f,.21f);door=make(o,tx[0]);o.clear();
  box(o,2,-.1f,0,18,.2f,14,.12f,.04f,.07f);
  const float w[][4]={{0,-7,14,.2f},{0,7,14,.2f},{-7,0,.2f,14},{7,-4,.2f,6},{7,4,.2f,6},{9,-3,4,.2f},{9,3,4,.2f},{11,0,.2f,6}};
  for(auto&k:w)box(o,k[0],1.75f,k[1],k[2],3.5f,k[3],.42f,.15f,.24f);
  box(o,7,3,0,.2f,1,2,.42f,.15f,.24f);box(o,9,.35f,-2.3f,2,.7f,1,.5f,.45f,.45f);box(o,10.4f,.3f,2.2f,.6f,.6f,.8f,.5f,.45f,.45f);box(o,10.85f,1.2f,0,.1f,.18f,.18f,.8f,.01f,.01f);
  const float desk[][2]={{-4,-3},{-4,0},{-4,3},{0,-1},{3.5f,2.5f}};
  for(auto&k:desk){box(o,k[0],.78f,k[1],1.4f,.08f,.7f,.16f,.07f,.06f);for(float s:{-.65f,.65f})box(o,k[0]+s,.37f,k[1],.06f,.74f,.6f,.1f,.04f,.04f);card(q,k[0]-.2f,1.03f,k[1],.3f,.42f,.55f,.45f,.38f);}
  room=make(o,tx[0]);posters=make(q,tx[2]);o.clear();q.clear();
  box(o,2,1,-6.5f,1,2,.7f,.55f,.45f,.5f);fridge=make(o,tx[0]);o.clear();
  card(o,2,1.25f,-6.14f,.9f,1.2f,.34f,.27f,.31f);morse=make(o,tx[1]);o.clear();
  disc(o,.17f,.22f,0,.12f,.11f,.1f);disc(o,.12f,.17f,.004f,0,0,0);eye=make(o,tx[0]);o.clear();
  disc(o,.17f,.22f,0,.6f,0,0);disc(o,.09f,.13f,.004f,.05f,0,0);red=make(o,tx[0]);o.clear();
  disc(o,.018f,.018f,.008f,.7f,.7f,.7f);dot=make(o,tx[0]);o.clear();
  card(o,0,2.5f,-3.5f,3,.75f,.35f,0,0);mission=make(o,tx[3]);
  const float palette[8][3]={{1,.36f,.57f},{1,.78f,.28f},{.36f,.84f,1},{.73f,.48f,1},{.45f,.95f,.63f},{1,.55f,.28f},{1,.86f,.91f},{.53f,.69f,1}};
  for(int i=0;i<8;i++){card(q,0,0,0,.16f,.09f,palette[i][0],palette[i][1],palette[i][2]);confetti[i]=make(q,tx[0]);q.clear();}
 }
 void toVoid(float*rig,float&flash){mode=2;rig[0]-=hx;rig[2]-=hz;rig[0]+=((int)(net.id/2%5)-2)*.8f;vx=rig[0];vz=rig[2];flash=1;}
 void update(float dt,XrSession ses,const XrView*v,const float*base,float hand[2][3],const bool*ok,const bool*grip,float*rig,float&flash){
  hx=base[0]+(v[0].pose.position.x+v[1].pose.position.x)/2;hz=base[2]+(v[0].pose.position.z+v[1].pose.position.z)/2;
  float h[2][3];for(int i=0;i<2;i++)for(int k=0;k<3;k++)h[i][k]=base[k]+hand[i][k];
  XrQuaternionf r=v[0].pose.orientation;
  Packet me{MAGIC,net.id,(uint32_t)(black>0?3:mode),ripTime>0?victim:0,{hx,base[1]+v[0].pose.position.y,hz},atan2f(2*(r.x*r.z+r.w*r.y),1-2*(r.x*r.x+r.y*r.y)),{}};
  for(int i=0;i<2;i++)for(int k=0;k<3;k++)me.hand[i][k]=ok[i]?h[i][k]:me.head[k];
  ripTime-=dt;black-=dt;if(net.tick(dt,me))black=8;
  if(black>0&&mode==2){rig[0]=vx;rig[2]=vz;return;}
  if(mode==0){
   if(!leave&&hypotf(hx-95,hz+95)<2){if(FILE*f=fopen(flag.c_str(),"w"))fclose(f);leave=.001f;}
   if(leave){leave+=dt;flash=std::min(1.f,leave);if(leave>1.5f&&!asked){asked=true;xrRequestExitSession(ses);}}
  }else if(mode==1){
   float&x=rig[0],&z=rig[2];x=std::max(-6.6f,std::min(10.6f,x));z=std::max(-6.6f,std::min(6.6f,z));
   if((px-7)*(x-7)<=0&&fabsf(z)>.8f)x=px;if(x>7)z=std::max(-2.7f,std::min(2.7f,z));px=x;pz=z;
   for(int i=0;i<2;i++)if(ok[i]&&hypotf(hypotf(h[i][0]-10.8f,h[i][1]-1.2f),h[i][2])<.22f){toVoid(rig,flash);break;}
  }else{
   if(!(grip[0]&&grip[1])){vx=rig[0];vz=rig[2];target=-1;return;} // one grip moves, two grips rip
   rig[0]=vx;rig[2]=vz;
   auto rip=[&](int k,float ex,float ez){
    if(target<0&&hypotf(h[0][0]-ex,h[0][2]-ez)<.6f&&hypotf(h[1][0]-ex,h[1][2]-ez)<.6f&&hypotf(h[0][0]-h[1][0],h[0][2]-h[1][2])<.6f)target=k;
    if(target!=k||hypotf(h[0][0]-h[1][0],h[0][2]-h[1][2])<=.85f)return false;
    target=-1;return true;};
   bool others=false;
   for(int i=0;i<8;i++){auto&q=net.peers[i];if(q.age<1&&q.p.mode==2){others=true;if(rip(10+i,q.p.head[0],q.p.head[2])){victim=q.p.id;ripTime=1;}}}
   if(!others)for(int i=0;i<3;i++)if(!dead[i]&&rip(i,(i-1)*1.3f,-2+(i==1?-.3f:.3f)))dead[i]=true;
   if(dead[0]&&dead[1]&&dead[2])remove(flag.c_str());
  }
 }
 void draw(const M&vp,GLint um,float t){
  auto d=[&](const Obj&o,const M&m){M mvp=vp*m;glUniformMatrix4fv(um,1,GL_FALSE,mvp.m);glBindTexture(GL_TEXTURE_2D,o.tex);glBindVertexArray(o.vao);glDrawArrays(GL_TRIANGLES,0,o.n);};
  for(auto&q:net.peers){if(q.age>=1||(int)q.p.mode!=mode)continue;const float*e=q.p.head;
   if(mode==2){M m=tr(e[0],e[1],e[2])*rot(1,atan2f(hx-e[0],hz-e[2])),talk=ident();talk.m[5]=1-.3f*fabsf(sinf(t*9));
    for(float s:{-.22f,.22f}){d(eye,m*tr(s,0,0)*talk);d(dot,m*tr(s,0,0));}}
   else{for(int i=0;i<2;i++)d(paw,tr(q.p.hand[i][0],q.p.hand[i][1],q.p.hand[i][2]));}}
  if(mode==0){d(door,ident());return;}
  if(mode==1){d(room,ident());d(posters,ident());d(fridge,ident());d(morse,ident());
   const float e[][3]={{-5,2.3f,-6},{5,1.2f,-5},{-6,1.6f,4},{0,2.8f,-6},{5.5f,2.5f,5}};
   for(auto&p:e){float a=hx<7?atan2f(hx-p[0],hz-p[2]):0;M m=tr(p[0],p[1],p[2])*rot(1,a);
    for(float s:{-.22f,.22f}){d(eye,m*tr(s,0,0));d(dot,m*tr(s,0,0));}}
   return;}
  float j=sinf(t*37)*.012f;d(mission,tr(j,0,0));
  for(auto&q:net.peers)if(q.age<1&&q.p.mode==2)return; // real players replace the stand-ins
  for(int i=0;i<3;i++){M m=tr((i-1)*1.3f+j,1.5f,-2+(i==1?-.3f:.3f));
   M talk=ident();talk.m[5]=1-.3f*fabsf(sinf(t*9+i*2));
   for(float s:{-.22f,.22f}){if(dead[i])d(red,m*tr(s*3,-.25f,0)*rot(2,s*4));else{d(eye,m*tr(s,0,0)*talk);d(dot,m*tr(s,0,0));}}}
 }
 void draw_confetti(const M&vp,GLint um,float age,float yaw,const float*center){
  auto d=[&](const Obj&o,const M&m){M mvp=vp*m;glUniformMatrix4fv(um,1,GL_FALSE,mvp.m);glBindTexture(GL_TEXTURE_2D,o.tex);glBindVertexArray(o.vao);glDrawArrays(GL_TRIANGLES,0,o.n);};
  float c=cosf(yaw),s=sinf(yaw);
  for(int i=0;i<72;i++){
   float phase=i*2.39996f,delay=(i%12)*.018f,fall=std::max(0.f,age-delay);
   float lx=sinf(phase+fall*2.7f)*(.45f+fall*.2f)+cosf(phase*.7f)*.22f;
   float lz=-1.7f-(i%7)*.28f;
   float x=lx*c+lz*s,z=-lx*s+lz*c;
   M m=tr(center[0]+x,center[1]+2.2f+(i%6)*.22f-fall*(1.25f+(i%4)*.16f),center[2]+z)
       *rot(1,yaw)*rot(2,phase+fall*(3.5f+(i%5)));
   d(confetti[i%8],m);
  }
 }
};
