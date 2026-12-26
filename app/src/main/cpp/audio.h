// Everything is synthesised: radioactive (geiger) clicks, low hum, distant screams, bubbling.
#pragma once
#include <aaudio/AAudio.h>
#include <atomic>
#include <cmath>
#include <cstdint>
struct Audio{
 std::atomic<float> heat{0},glitch{0},pan{0};
 AAudioStream*st=nullptr;float echo[15600]={},click=0,h1=0,h2=0,u=1,base=800,ph=0,bub=0,bf=200,bp=0;int ei=0;uint32_t rs=1;
 float rnd(){rs^=rs<<13;rs^=rs>>17;rs^=rs<<5;return rs*2.3283064e-10f;}
 static float osc(float&p,float f){p+=f/48000;p-=floorf(p);return sinf(6.2831853f*p);}
 void render(float*o,int n){float h=heat,g=glitch,pn=pan;
  for(int i=0;i<n;i++){
   if(rnd()<(h*h*70+h*3)/48000)click=1;click*=.93f;
   float s=click*(rnd()-.5f)*.6f+h*h*.06f*(osc(h1,55)+osc(h2,58.5f));
   if(u>=1&&h>.2f&&rnd()<h*.35f/48000){u=0;base=600+rnd()*500;}
   float cry=0;
   if(u<1){u+=1/(48000*1.8f);float e=sinf(3.14159f*std::min(u,1.f));
    float w=6.2831853f*ph;ph+=base*(1+.45f*e-.3f*u)*(1+.04f*sinf(u*75))/48000;ph-=floorf(ph);
    cry=(sinf(w)+.5f*sinf(2*w)+.35f*sinf(3*w)+(rnd()-.5f)*.8f)*e*e*.04f*h;}
   float d=echo[ei];echo[ei]=cry+d*.5f;ei=(ei+1)%15600;s+=cry*.35f+d*.8f;
   if(rnd()<g*18/48000){bub=1;bf=120+rnd()*300;}
   bf*=1.00012f;bub*=.9992f;s+=osc(bp,bf)*bub*g*.18f;
   o[i*2]=s*(1-.6f*pn);o[i*2+1]=s*(1+.6f*pn);}
 }
 static aaudio_data_callback_result_t cb(AAudioStream*,void*me,void*out,int32_t n){((Audio*)me)->render((float*)out,n);return AAUDIO_CALLBACK_RESULT_CONTINUE;}
 void start(){AAudioStreamBuilder*b;if(AAudio_createStreamBuilder(&b)!=AAUDIO_OK)return;
  AAudioStreamBuilder_setFormat(b,AAUDIO_FORMAT_PCM_FLOAT);AAudioStreamBuilder_setChannelCount(b,2);AAudioStreamBuilder_setSampleRate(b,48000);
  AAudioStreamBuilder_setDataCallback(b,cb,this);
  if(AAudioStreamBuilder_openStream(b,&st)==AAUDIO_OK)AAudioStream_requestStart(st);else st=nullptr;
  AAudioStreamBuilder_delete(b);}
 void stop(){if(st){AAudioStream_requestStop(st);AAudioStream_close(st);st=nullptr;}}
};
