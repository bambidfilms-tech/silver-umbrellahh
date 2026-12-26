#pragma once
// LAN play: broadcasts to find server.py, then talks to it directly (UDP 2456).
#include <cstdint>
#include <ctime>
#include <sys/socket.h>
#include <netinet/in.h>
#include <fcntl.h>
#include <unistd.h>
struct Packet{uint32_t magic,id,mode,victim;float head[3],yaw,hand[2][3];};
static const uint32_t MAGIC=0x314E4D4B;
struct Net{
 struct Peer{Packet p{};float age=99;}peers[8];
 int fd=-1;uint32_t id=1;sockaddr_in server{};float timer=0,silent=0;
 void findServer(){server.sin_family=AF_INET;server.sin_port=htons(2456);server.sin_addr.s_addr=INADDR_BROADCAST;}
 void init(){fd=socket(AF_INET,SOCK_DGRAM,0);int on=1;setsockopt(fd,SOL_SOCKET,SO_BROADCAST,&on,sizeof on);fcntl(fd,F_SETFL,O_NONBLOCK);
  timespec t;clock_gettime(CLOCK_REALTIME,&t);id=(uint32_t)(t.tv_nsec^(t.tv_sec<<20))|1;findServer();}
 bool tick(float dt,const Packet&me){ // true if another player ripped me
  for(auto&q:peers)q.age+=dt;
  silent+=dt;if(silent>3){findServer();silent=0;}
  timer+=dt;if(timer>.05f){timer=0;sendto(fd,&me,sizeof me,0,(sockaddr*)&server,sizeof server);}
  bool hit=false;Packet in;sockaddr_in from;socklen_t len=sizeof from;
  while(recvfrom(fd,&in,sizeof in,0,(sockaddr*)&from,&len)==(ssize_t)sizeof in){
   if(in.magic!=MAGIC)continue;server=from;silent=0;if(in.id==id)continue;if(in.victim==id)hit=true;
   Peer*s=nullptr;for(auto&q:peers)if(q.p.id==in.id){s=&q;break;}
   if(!s)for(auto&q:peers)if(q.age>3){s=&q;break;}
   if(s){s->p=in;s->age=0;}}
  return hit;}
};
