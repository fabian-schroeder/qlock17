#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <iostream>
#include "../qlock17/layout.h"
#include "../qlock17/control.h"
#include "../qlock17/weather.h"
#include "../qlock17/gesture.h"
#include "../qlock17/effects.h"
#include "../qlock17/moon.h"
#define CHECK(x) do{ if(!(x)){printf("FEHLER Zeile %d: %s\n",__LINE__,#x); exit(1);} }while(0)
const std::u32string G[17]={U"FGNTHYNAÖPQOZISUP",U"EVESFISTUAHJTACBE",U"HCSJNLDREIVIERTEL",U"IZEHNÖFÜNFZWANZIG",U"QURJHSYBIÜGSWVOCW",U"NACHÖDVORPVTHALBL",U"UTZWÖLFEINSZRKSAD",U"ANFBRHJSIEBENWVWI",U"ZZWEIELFÜNFNEUNYP",U"ODREIPVIERFÄZEHNÄ",U"NEBELÜLMFUÄTEILSX",U"ACHTSECHSDUNSTXQN",U"MEISTZHEITEREGENA",U"SCHNEEFALLUHRFATV",U"KSONNIGKSGEWITTER",U"SWBÖSCBEWÖLKTETUG",U"MGRAUPELÄMÖGLICHL"};
std::string u8(char32_t c){std::string s; if(c<128)s+=char(c); else{s+=char(0xC0|c>>6);s+=char(0x80|(c&63));} return s;}
// liest das Bild wie ein Mensch: von oben nach unten, Lücken = Wortgrenzen
std::string readFrame(const WordList&l){ Frame f; f.clear(); f.words(l,WHITE); 
  // Wörter getrennt nach Liste, aber nach Leseposition sortiert
  std::string o; for(int r=0;r<17;r++) for(int c=0;c<17;c++) for(int i=0;i<l.n;i++) if(l.w[i].row==r&&l.w[i].col==c){ if(o.size())o+=" "; for(int k=0;k<l.w[i].len;k++){CHECK(f.px[r][c+k].r==255); o+=u8(G[r][c+k]);} }
  return o;}
int main(int argc,char**argv){
  for(auto&g:G)CHECK(g.size()==17);
  for(int c=0;c<100;c++)for(int k=0;k<2;k++){Weather x;x.code=c;x.day=k;x.hint=true;x.hintCode=c;for(int h=0;h<2;h++){auto l=weatherWords(x,h);for(int i=0;i<l.n;i++)CHECK(l.w[i].row>=10);}}  // nie unter den Ziffern
  const char*H[]={"ZWÖLF","EINS","ZWEI","DREI","VIER","FÜNF","SECHS","SIEBEN","ACHT","NEUN","ZEHN","ELF"};
  const char*P[]={"","FÜNF NACH ","ZEHN NACH ","VIERTEL NACH ","ZWANZIG NACH ","FÜNF VOR HALB ","HALB ","FÜNF NACH HALB ","ZWANZIG VOR ","VIERTEL VOR ","ZEHN VOR ","FÜNF VOR "};
  float maxma=0;
  for(int h=0;h<24;h++)for(int m=0;m<60;m++){int q=(h*60+m+2)/5%288,s=q%12,hh=q/12; std::string e="ES IST "; 
    if(s==0) e+=(hh%12==1?std::string("EIN"):H[hh%12])+std::string(" UHR"); else e+=P[s]+std::string(H[(hh+(s>=5))%12]);
    auto l=timeWords(h,m); auto g=readFrame(l); if(g!=e){printf("%d:%d '%s' statt '%s'\n",h,m,g.c_str(),e.c_str());return 1;}
    Frame f;f.clear();f.words(l,WHITE); maxma=std::max(maxma,frameMilliamps(f,1)); if(argc>1&&h==3&&m%5==0)puts(g.c_str());}
  printf("1440 Minuten ok, hoechster LED-Strom Uhrzeit %.0f mA\n",maxma);
  auto Z=[](int h,int m){return readFrame(timeWords(h,m));};
  CHECK(Z(14,12)=="ES IST ZEHN NACH ZWEI");CHECK(Z(14,13)=="ES IST VIERTEL NACH ZWEI");CHECK(Z(14,17)=="ES IST VIERTEL NACH ZWEI");CHECK(Z(14,18)=="ES IST ZWANZIG NACH ZWEI");
  CHECK(Z(14,57)=="ES IST FÜNF VOR DREI");CHECK(Z(14,58)=="ES IST DREI UHR");CHECK(Z(15,2)=="ES IST DREI UHR");CHECK(Z(15,3)=="ES IST FÜNF NACH DREI");
  CHECK(Z(23,58)=="ES IST ZWÖLF UHR");CHECK(Z(0,2)=="ES IST ZWÖLF UHR");CHECK(Z(11,58)=="ES IST ZWÖLF UHR");CHECK(Z(12,58)=="ES IST EIN UHR");CHECK(Z(0,58)=="ES IST EIN UHR");CHECK(Z(12,28)=="ES IST HALB EINS");
  // Matrix
  for(int c=0;c<4;c++)for(int r=0;r<2;r++){bool seen[289]={};int py=-1,px=-1; int pos[289][2];
    for(int y=0;y<17;y++)for(int x=0;x<17;x++){int i=ledIndex(y,x,Corner(c),Run(r),true);CHECK(i>=0&&i<289&&!seen[i]);seen[i]=1;pos[i][0]=y;pos[i][1]=x;}
    for(int i=1;i<289;i++)CHECK(abs(pos[i][0]-pos[i-1][0])+abs(pos[i][1]-pos[i-1][1])==1);
    CHECK(pos[0][0]==(c>=2?16:0)&&pos[0][1]==(c&1?16:0)); CHECK((pos[1][0]==pos[0][0])==(r==0)); (void)py;(void)px;}
  // Strom: alles weiß
  Frame w; for(auto&r:w.px)for(auto&p:r)p=WHITE;
  for(int i=0;i<=100;i++){float s=limitScale(w,i/100.f);CHECK(frameMilliamps(w,s)<=2000);} 
  printf("alles weiss: %.0f mA ungebremst, %.0f mA begrenzt\n",frameMilliamps(w,1),frameMilliamps(w,limitScale(w,1)));
  // Wetter
  // Stunden enden bei 7200, 10800, ... (= 2:00, 3:00, ... Uhr UTC); p/c = Wahrscheinlichkeit und Code
  struct Hr{int p,c;};
  auto J=[](std::string cur,std::vector<Hr> h){std::string t,p,c;for(size_t i=0;i<h.size();i++){std::string k=i?",":"";t+=k+std::to_string(7200+3600*i);p+=k+std::to_string(h[i].p);c+=k+std::to_string(h[i].c);}
    return "{\"current\":{\"time\":1000,\"interval\":900,"+cur+"},\"hourly\":{\"time\":["+t+"],\"precipitation_probability\":["+p+"],\"weather_code\":["+c+"]}}";};
  auto R=[&](std::string j,time_t now,bool page){Weather x;CHECK(parseWeather(j,now,x));return readFrame(weatherWords(x,page));};
  const std::string sun=R"("temperature_2m":12.4,"weather_code":0,"is_day":1)";
  const time_t t20=7200+1200,t40=7200+2400;  // 2:20 und 2:40 Uhr
  std::vector<Hr> dry={{90,61},{0,0},{0,0},{0,0},{0,0},{0,0}};   // vergangene Stunde zählt nie
  CHECK(R(J(sun,dry),t20,1)=="SONNIG");
  for(int k=1;k<6;k++){auto h=dry;h[k]={50,61};
    CHECK(R(J(sun,h),t20,0)=="SONNIG");
    CHECK(R(J(sun,h),t20,1)==(k<=3?"REGEN MÖGLICH":"SONNIG"));   // bis 5:20: Stunden bis 3, 4, 5 Uhr
    CHECK(R(J(sun,h),t40,1)==(k<=4?"REGEN MÖGLICH":"SONNIG"));   // bis 5:40: auch die bis 6 Uhr
    h[k].p=49;CHECK(R(J(sun,h),t40,1)=="SONNIG");}
  CHECK(R(J(sun,{{0,0},{95,61},{50,95},{90,61},{0,0},{0,0}}),t20,1)=="GEWITTER MÖGLICH");  // Vorrang
  CHECK(R(J(sun,{{0,0},{95,61},{49,95},{90,61},{0,0},{0,0}}),t20,1)=="REGEN MÖGLICH");     // unter Schwelle
  CHECK(R(J(sun,{{0,0},{60,61},{80,73},{0,0},{0,0},{0,0}}),t20,1)=="SCHNEEFALL MÖGLICH");
  CHECK(R(J(R"("temperature_2m":-3.6,"weather_code":2,"is_day":1)",{{0,0},{60,3}}),t20,1)=="SCHNEEFALL MÖGLICH");
  CHECK(R(J(R"("temperature_2m":9,"weather_code":80,"is_day":1)",{{0,0},{90,61}}),t20,1)=="REGEN");
  // Sichtweite
  auto V=[&](int code,const char*v){return R(J("\"temperature_2m\":5,\"weather_code\":"+std::to_string(code)+",\"is_day\":1,\"visibility\":"+v,dry),t20,0);};
  for(int c=0;c<=3;c++){CHECK(V(c,"5000")=="DUNST");CHECK(V(c,"1000.0")=="DUNST");CHECK(V(c,"999")=="NEBEL");CHECK(V(c,"0")=="NEBEL");CHECK(V(c,"5001")!="DUNST");CHECK(V(c,"null")==V(c,"24000"));}
  CHECK(V(0,"null")=="SONNIG");CHECK(V(45,"3000")=="NEBEL");CHECK(V(61,"3000")=="REGEN");
  CHECK(R(J(sun+",\"visibility\":3000",{{0,0},{70,95}}),t20,1)=="GEWITTER MÖGLICH");
  CHECK(parseVisibility(std::string(R"({"hourly":{"time":[7200],"visibility":[3200.0]}})"))==3200);
  CHECK(parseVisibility(std::string(R"({"hourly":{"time":[7200],"visibility":[null]}})"))<0);
  CHECK(parseVisibility(std::string(R"({"error":true})"))<0);CHECK(parseVisibility(std::string("<html>"))<0);
  int codes[]={0,1,2,3,45,48,51,53,55,56,57,61,63,65,66,67,71,73,75,77,80,81,82,85,86,95,96,97,99};
  for(int d=1;d>=0;d--)for(int c:codes){Weather x;x.code=c;x.day=d;auto s=readFrame(weatherWords(x,false));CHECK(s.size());if(argc>1)printf("%d/%d %s\n",c,d,s.c_str());}
  {Weather x;CHECK(!parseWeather(std::string("{\"error\":true}"),0,x));CHECK(!parseWeather(std::string("<html>"),0,x));
   CHECK(parseWeather(J(R"("temperature_2m":-0.4,"weather_code":0,"is_day":0)",dry),t20,x)&&x.temperature==0);}
  // Temperatur: rechtsbündig, kein Gradzeichen, richtige Farbe
  for(int t=-99;t<=99;t++){Frame f;f.clear();drawTemperature(f,t);int lo=99,hi=-1;bool top=0,bot=0;for(int r=0;r<17;r++)for(int c=0;c<17;c++){auto q=f.px[r][c];if(q.r||q.g||q.b){CHECK(r<=8);top|=r==0;bot|=r==8;lo=std::min(lo,c);hi=std::max(hi,c);CHECK((q.r>0)==(t>=0)&&(q.b>0)==(t<=0));}}
    CHECK(top&&bot);CHECK(hi==15);CHECK(abs(t)>9?(lo>=1&&lo<=2):(lo>=9&&lo<=10));}
  // Strom: jede Temperatur mit jedem Wetterwort und Hinweis bleibt unter 2 A
  {float worst=0,low=1;int wt=0;for(int t=-99;t<=99;t++)for(int c:codes)for(int k=0;k<2;k++){Weather x;x.code=c;x.hintCode=c;x.hint=k;x.visibility=24000;Frame f;f.clear();drawTemperature(f,t);f.words(weatherWords(x,k),WHITE);
     for(float b:{.05f,.3f,.7f,1.f}){float s=limitScale(f,b);CHECK(s<=b&&frameMilliamps(f,s)<=LED_LIMIT_MA);}
     float s=limitScale(f,1);if(t>=-20&&t<=40&&s<low){low=s;wt=t;worst=frameMilliamps(f,1);}}
   printf("Wetter-Strom, -20 bis 40 Grad: hoechstens %.0f mA (bei %d Grad), gedimmt auf %.0f %%\n",worst,wt,low*100);
   for(int t:{-5,0,3,8,12,23,28}){Weather x;Frame f;f.clear();drawTemperature(f,t);f.words(weatherWords(x,0),WHITE);printf("  %d SONNIG: %.0f mA, %.0f %%\n",t,frameMilliamps(f,1),100*limitScale(f,1));}}
  // Mond
  {CHECK(moonAge(MOON_EPOCH)<.001f);CHECK(fabsf(moonAge(MOON_EPOCH+86400*10)-10)<.001f);CHECK(moonAge(MOON_EPOCH-86400)>28.5f);
   CHECK(fabsf(moonAge(1800627600)-14.3f)<1.1f);      // Vollmond 22.1.2027
   Frame m;int n=0;drawMoon(m,MOON_MONTH/2,25);for(auto&r:m.px)for(auto&q:r){n+=q.r>0;CHECK(q.r==0||q.r==255);}CHECK(n==225);
   drawMoon(m,0,25);for(auto&r:m.px)for(auto&q:r)CHECK(q.r==0||q.r==25);
   float prev=-1;for(float a=0;a<MOON_MONTH;a+=.05f){drawMoon(m,a,25);float l=0,ri=0,sum=0;for(int r=0;r<17;r++)for(int c=0;c<17;c++){int v=m.px[r][c].r;CHECK(m.px[16-r][c].r==v);sum+=v;(c<8?l:ri)+=c==8?0:v;}
     if(a>1&&a<13)CHECK(ri>l);if(a>17&&a<28)CHECK(l>ri);if(a<MOON_MONTH/2)CHECK(sum>=prev-1);else CHECK(sum<=prev+1);prev=sum;
     // beleuchtete Fläche stimmt mit der Formel überein
     float lit=(sum/225-25)/230,want=(1-cosf(2*M_PI*a/MOON_MONTH))/2;if(a>.5f&&a<MOON_MONTH-.5f)CHECK(fabsf(lit-want)<.05f);}
   for(float b=.01f;b<=.5f;b+=.003f){float s=std::min(b,MOON_MAX);int d=moonDark(s);CHECK(int(d*s)>=1);if(b>=.04f)CHECK(int(255*s)>=6*int(d*s));drawMoon(m,14.7f,d);CHECK(limitScale(m,s)==s);}
   drawMoon(m,MOON_MONTH/2,25);printf("Vollmond: %.0f mA\n",frameMilliamps(m,MOON_MAX));
   // Wischen: jede Spalte behält die Helligkeit ihres Screens, Strom bleibt begrenzt
   Frame t,w,o;t.clear();t.words(timeWords(12,20),WHITE);w.clear();drawTemperature(w,0);Weather x;x.hint=true;w.words(weatherWords(x,1),WHITE);const Frame*const sc[3]={&t,&w,&m};
   for(float b:{.04f,.5f,1.f}){float ss[3]={b,limitScale(w,b),std::min(b,MOON_MAX)};for(int off=0;off<=34;off++){compose(o,sc,off);float col[17];for(int c=0;c<17;c++)col[c]=ss[(c+off)/17];float k=limitFactor(o,col),ma=289;
      for(int r=0;r<17;r++)for(int c=0;c<17;c++){auto q=o.px[r][c];ma+=(int(q.r*col[c]*k)+int(q.g*col[c]*k)+int(q.b*col[c]*k))*20/255.f;}CHECK(ma<=LED_LIMIT_MA);if(b<=.5f&&off%17==0)CHECK(k==1);
      if(off==0)CHECK(!memcmp(&o,&t,sizeof o));if(off==17)CHECK(!memcmp(&o,&w,sizeof o));if(off==34)CHECK(!memcmp(&o,&m,sizeof o));}}}
  // Überblenden: gemeinsame Wörter stehen still, die anderen gehen gleichmäßig
  {Frame a,b,f;CrossFade x;a.clear();a.words(timeWords(14,12),WHITE);b.clear();b.words(timeWords(14,13),WHITE);
   f=a;x.apply(f,1000,true);CHECK(!memcmp(&f,&a,sizeof f)&&!x.active());f=a;x.apply(f,1010,false);CHECK(!memcmp(&f,&a,sizeof f)&&!x.active());
   Frame prev=a;const float ia=frameMilliamps(a,1),ib=frameMilliamps(b,1);
   for(uint32_t t=2000;t<=2000+CHANGE_MS+20;t+=12){f=b;x.apply(f,t,false);
     for(int r=0;r<17;r++)for(int c=0;c<17;c++){int p=a.px[r][c].r,q=b.px[r][c].r,v=f.px[r][c].r,w=prev.px[r][c].r;if(p==q)CHECK(v==p);else{CHECK(q>p?v>=w:v<=w);CHECK(abs(v-w)<=8);}}
     float i=frameMilliamps(f,1);CHECK(i<=std::max(ia,ib)+1);prev=f;}
   CHECK(!memcmp(&f,&b,sizeof f)&&!x.active());
   // Wechsel mitten im Überblenden springt nicht
   f=a;x.apply(f,5000,false);f=a;x.apply(f,5000+CHANGE_MS/2,false);prev=f;f=b;x.apply(f,5000+CHANGE_MS/2+1,false);
   for(int r=0;r<17;r++)for(int c=0;c<17;c++)CHECK(abs(f.px[r][c].r-prev.px[r][c].r)<=2);}
  // Ausschalt-Animation
  {Weather x;x.hint=true;Frame src[4],o;src[0].clear();src[0].words(timeWords(12,20),WHITE);src[1].clear();drawTemperature(src[1],28);src[1].words(weatherWords(x,1),WHITE);src[2].clear();drawTemperature(src[2],0);src[2].words(weatherWords(x,1),WHITE);src[3].clear();
   auto lit=[](Frame&f){int n=0;for(auto&r:f.px)for(auto&q:r)n+=(q.r|q.g|q.b)!=0;return n;};
   for(auto&s:src){CHECK(crtOff(o,s,0,1,1.5f)==1&&!memcmp(&o,&s,sizeof o));int prev=289;float pl=9;
     for(int i=0;i<=1000;i++){float p=i/1000.f,l=crtOff(o,s,p,1,1.5f);int n=lit(o);CHECK(l>=0&&l<=1.5f);
       for(int r=0;r<17;r++)for(int c=0;c<17;c++)if((o.px[r][c].r|o.px[r][c].g|o.px[r][c].b)&&p>=.31f)CHECK(r==8);
       if(p>=.31f&&p<.41f)CHECK(n==17);if(p>=.41f&&p<1){CHECK(n<=prev&&n>=1&&n%2==1);CHECK(o.px[8][8].r==255);}if(p>=.67f&&p<1){CHECK(n==1&&l<=pl);}prev=n;pl=l;
       for(float b:{.05f,.5f,1.f}){float sc=std::min(b*l,1.f);CHECK(frameMilliamps(o,limitScale(o,sc))<=LED_LIMIT_MA);}}
     CHECK(crtOff(o,s,1,1,1.5f)==0&&lit(o)==0);CHECK(crtOff(o,s,5,1,1.5f)==0&&lit(o)==0);}
   if(argc>1)for(float p:{0.f,.15f,.25f,.3f,.35f,.5f,.6f,.7f,.95f}){float l=crtOff(o,src[1],p,1,1.5f);printf("p=%.2f Faktor %.2f\n",p,l);for(auto&r:o.px){for(auto&q:r)putchar((q.r|q.g|q.b)?(q.g?'W':'r'):'.');puts("");}}}
  // Zeitplan
  PowerSchedule p;p.tick(21);CHECK(p.on);p.on=false;p.tick(21);CHECK(!p.on);p.on=true;p.tick(22);CHECK(!p.on);p.on=true;p.tick(23);p.tick(3);CHECK(p.on);p.tick(6);p.on=false;p.tick(7);CHECK(p.on);p.on=false;p.tick(12);CHECK(!p.on);p.tick(22);CHECK(!p.on);p.tick(7);CHECK(p.on);
  // Helligkeit: Rauschen darf nichts ändern, echter Wechsel gleitet
  {BrightnessControl b;srand(1);float lo=9,hi=-9,v=0;for(int i=0;i<3000;i++){v=b.update((LIGHT_RAW_DARK+LIGHT_RAW_BRIGHT)/2+rand()%81-40,.1);if(i>100){lo=std::min(lo,v);hi=std::max(hi,v);}}
   CHECK(hi-lo<0.002);float prev=v,maxstep=0;for(int i=0;i<400;i++){v=b.update(LIGHT_RAW_BRIGHT,.1);maxstep=std::max(maxstep,fabsf(v-prev));CHECK(v>=prev-1e-4);prev=v;}CHECK(v>.97*BRIGHTNESS_MAX);CHECK(maxstep<.03);
   for(int i=0;i<400;i++)v=b.update(0,.1);CHECK(v<BRIGHTNESS_MIN+.01);}
  // Gesten
  auto run=[](int ms,auto fn){GestureDetector g;Gesture res=Gesture::None;int cnt=0;auto t=[&](Gesture x){if(x!=Gesture::None){res=x;cnt++;}};
    for(int i=0;i<ms;i+=6){int s[4];fn(float(i)/ms,s);t(g.feed(s[0],s[1],s[2],s[3],1000+i));t(g.finish(1000+i));}
    for(int i=0;i<200;i+=15)t(g.finish(1000+ms+i));CHECK(cnt<=1);return res;};
  auto swipe=[](int a,int b){return [=](float p,int*s){float e=60+140*sinf(p*3.14159f);float k=.6f*(1-2*p);s[0]=s[1]=s[2]=s[3]=e*(1-.6f*fabsf(1-2*p)+0);s[a]=e*(1+k)*.6f;s[b]=e*(1-k)*.6f;};};
  for(int ms:{120,250,500,900}){// APDS-Konvention: steigt (L-R), geht die Hand nach rechts
    auto a=run(ms,swipe(3,2)),b=run(ms,swipe(2,3));if(a!=direction(20,0,GESTURE_ROTATION)||b!=direction(-20,0,GESTURE_ROTATION)){printf("Wischen %d ms: %s, %s\n",ms,gestureName(a),gestureName(b));return 1;}}
  printf("wisch: %s / %s / %s\n",gestureName(run(300,swipe(3,2))),gestureName(run(300,swipe(2,3))),gestureName(run(300,swipe(0,1))));
  auto push=[](float p,int*s){for(int i=0;i<4;i++)s[i]=35+180*sinf(p*3.14159f)+i;};
  for(int ms:{800,2000,5000,20000})CHECK(run(ms,push)==Gesture::Near);
  CHECK(run(300,push)==Gesture::None);   // zu kurz
  CHECK(direction(2,1,0)==Gesture::None);CHECK(direction(-8,10,0)==Gesture::Left);CHECK(direction(-2,10,0)==Gesture::Down);
  // Mehrere Bewegungen hintereinander: jede schaltet genau einmal um, ein kurzer Aussetzer zählt nicht
  {GestureDetector g;bool on=true;uint32_t now=1000;auto t=[&](Gesture x){if(x==Gesture::Near)on=!on;};
   auto hand=[&](int ms){for(int i=0;i<ms;i+=6,now+=6){t(g.feed(200,200,200,200,now));t(g.finish(now));}};
   auto away=[&](int ms){for(int i=0;i<ms;i+=15,now+=15)t(g.finish(now));};
   hand(1500);CHECK(!on);away(200);hand(900);CHECK(!on);away(900);hand(700);CHECK(on);hand(8000);CHECK(on);away(900);hand(600);CHECK(!on);
   away(900);hand(15000);CHECK(on);away(900);hand(600);CHECK(!on);}   // auch nach sehr langem Halten
  for(int k=0;k<4;k++){int c=0;for(int r=0;r<360;r+=90)c+=direction(k==0?70:k==1?-70:5,k==2?70:k==3?-70:5,r)==Gesture::Left;CHECK(c==1);}
  if(argc>1&&std::string(argv[1])=="dump"){auto d=[](Frame&f){for(auto&r:f.px){for(auto&q:r)fprintf(stderr,"%d,%d,%d ",q.r,q.g,q.b);fprintf(stderr,"\n");}};
    Frame f;f.clear();f.words(timeWords(15,45),WHITE);d(f);Weather x;x.temperature=12;x.hint=true;for(int k=0;k<2;k++){f.clear();drawTemperature(f,23);f.words(weatherWords(x,k),WHITE);d(f);}
    f.clear();drawTemperature(f,-7);x.code=73;f.words(weatherWords(x,0),WHITE);d(f);drawMoon(f,moonAge(1798889857),25);d(f);drawMoon(f,10.5f,25);d(f);}
  puts("ALLE TESTS OK");
}
