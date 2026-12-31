#include <cstdio>
#include <random>
#include <functional>
#include <string>
#include "../qlock17/gesture.h"
// Simulierte Handbewegungen vor dem Sensor, mit verschieden starker Reflexion der Frontscheibe
std::mt19937 R(7);float U(float a,float b){return std::uniform_real_distribution<float>(a,b)(R);}float G(float s){return std::normal_distribution<float>(0,s)(R);}
// Position (cm) und Stärke über die Zeit -> Dioden; Engine-Schwellen nachgebildet
template<class D,class E>std::string sim(D&d,float T,std::function<void(float,float&,float&,float&)>pos,float w,float sep,float gain[4],float base,float gpenth,float gexth,uint32_t&now,E name,bool&on){
  std::string out;
  for(float t=-150;t<T+2500;t+=5,now+=5){float x,y,A;pos(t/T,x,y,A);int v[4];float off[4][2]={{0,-sep},{0,sep},{-sep,0},{sep,0}};
    // Konvention des Sensors: (l-r) steigt bei Bewegung nach rechts
    for(int i=0;i<4;i++){float dx=x+off[i][0]*-1*-1*(1),dy=y+off[i][1];float q=A*gain[i]*expf(-(dx*dx+dy*dy)/(w*w))+base+G(1.5);v[i]=q<0?0:q>255?255:q;}
    float mx=std::max(std::max(v[0],v[1]),std::max(v[2],v[3]));if(!on&&mx>=gpenth)on=true;if(on&&mx<gexth)on=false;
    if(on){auto g=d.feed(v[1],v[0],v[2],v[3],now);if((int)g)out+=std::string(name(g))+" ";}
    auto g=d.finish(now);if((int)g)out+=std::string(name(g))+" ";}
  return out;}
int main(){bool fail=false;
  for(float base:{0.f,15.f,25.f,35.f})for(int kind=0;kind<6;kind++){int ok=0,bad=0,M=400;
    GestureDetector dn;uint32_t nn=1000;bool on1=true;
    // Ruhephase
    float g1[4]={1,1,1,1};auto rest=[](float,float&x,float&y,float&A){x=y=0;A=0;};
    sim(dn,5000,rest,4,.7,g1,base,30,20,nn,gestureName,on1);
    for(int m=0;m<M;m++){float g[4];for(auto&q:g)q=U(.75,1.25);float A,T,ang=0,w=U(3,5),sep=U(.4,1.);int dir=m%2?1:-1;std::function<void(float,float&,float&,float&)>f;std::string want=dir>0?"nach rechts ":"nach links ";
      if(kind<=2){A=kind==0?U(120,250):kind==1?U(50,110):U(80,220);T=kind==2?U(500,900):U(120,450);ang=U(-.6,.6);float yo=U(-1.5,1.5);f=[=](float p,float&x,float&y,float&a){float s=(p-.5)*20*dir;x=s*cosf(ang);y=s*sinf(ang)+yo;a=A;};}
      else if(kind==3){A=U(110,250);T=U(900,2500);float ox=U(-1.2,1.2),oy=U(-1.2,1.2);want="annaehern ";f=[=](float p,float&x,float&y,float&a){x=ox;y=oy;a=p<0||p>1?0:A*std::min(1.f,std::min(p,1-p)*T/200);};}
      else if(kind==4){A=U(110,250);T=U(150,400);float ox=U(-1.2,1.2),oy=U(-1.2,1.2);want="";f=[=](float p,float&x,float&y,float&a){x=ox;y=oy;a=p<0||p>1?0:A*sinf(p*3.14159f);};}
      else{A=U(100,230);T=900;f=[=](float p,float&x,float&y,float&a){ // hin, 0.35s Pause, zurück
          float s=p<.3?(p/.3f-.5f)*20:p<.65?10+4:(.5f-(p-.65f)/.35f)*20;x=s*dir;y=0;a=A;};}
      auto a=sim(dn,T,f,w,sep,g,base,30,20,nn,gestureName,on1);
      ok+=a==want;bad+=a!=want&&a!="";}
    const char*K[]={"Wischen nah","Wischen fern","Wischen langsam","Annaehern","kurz antippen","Wischen+Rueckweg"};
    printf("Ruhepegel %2.0f %-17s richtig %3d%% falsch %3d%%\n",base,K[kind],ok*100/M,bad*100/M);if(ok<M*.93||bad>M*.02)fail=true;}
  puts(fail?"FEHLER":"GESTEN OK");return fail;
}
