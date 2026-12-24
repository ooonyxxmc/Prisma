// Tela do Reverse, incluida no Panel do Reverb. Botoes em ingles, explicacoes em portugues, como no resto do painel.
bool reversa=false,levar=false;int alca=0;std::vector<float> ondaSom,ondaClip;const void* vistoSom=nullptr;int vistoClip=-1,vistoVersao=-1;String aviso;
R entradaReversa(){return {842,TOPO+VH-46,92,38};}
R pistaSom(){return {34,98,892,106};}R pistaClip(){return {34,226,892,92};}
R botaoReverso(int k){constexpr int x[]={20,176,302,428,614,800},w[]={148,118,118,178,118,140};return {x[k],338,w[k],40};}
static constexpr int revIds[]={RevDecay,RevTone,RevOver,RevLevel};static constexpr const char* revNomes[]={"DECAY","TONE","OVERLAP","LEVEL"};
R revKnob(int k){return {20+230*k,418,230,180};}R revCampo(int k){const auto r=revKnob(k);return {r.getX()+55,r.getY()+126,120,28};}
int xClip(float pct){return pistaClip().getX()+int(pistaClip().getWidth()*pct*.01f);}
void ondas(){auto& v=fx.reverso;const juce::ScopedLock l(fx.travaReverso);if(vistoVersao==fx.versaoReverso)return;vistoVersao=fx.versaoReverso;
 auto faz=[](std::vector<float>& o,const std::vector<float>* c,int n,int px){o.assign(size_t(px),0.f);if(n<1)return;float m=1e-9f;for(int k=0;k<px;k++){float p=0;for(int64_t i=int64_t(n)*k/px,f=std::max(i+1,int64_t(n)*(k+1)/px);i<f&&i<n;i++)p=std::max({p,std::fabs(c[0][size_t(i)]),std::fabs(c[1][size_t(i)])});o[size_t(k)]=p;m=std::max(m,p);}for(auto& z:o)z/=m;};
 faz(ondaClip,v.clip.c,v.clip.n(),pistaClip().getWidth()/2);if(v.som)faz(ondaSom,v.som->c,v.som->n(),pistaSom().getWidth()/2);else ondaSom.clear();}
void paraGravacao(){const bool ok=fx.paraReverso();if(ok){put(RevStart,0);put(RevEnd,100);put(RevOn,1);aviso=String::fromUTF8(fx.reverso.clip.inicio==ox::Reverso::Nada?"Trecho pronto. O host não informou o tempo: use PLAY para ouvir e DRAG WAV para levar à faixa.":"Trecho pronto. Com SYNC aceso, o crescendo toca no lugar certo da música.");}else aviso=String::fromUTF8("Nada foi gravado. Toque a faixa enquanto RECORD estiver aceso.");fx.atualizaReverso(false);}
void relogioReverso(){auto& v=fx.reverso;if(v.gravando&&v.gravados>=int(v.fila[0].size()))paraGravacao();fx.atualizaReverso(true);}
void paintReverso(Graphics& g){
 namespace A=prisma::analog;auto& v=fx.reverso;ondas();const bool tem=v.clip.n()>0,grava=v.gravando;const Colour lilas=mint.brighter(.45f);
 auto label=[&](const String& s,R r,float h,Colour c,juce::Justification j=juce::Justification::centredLeft){prisma::ui::rotulo(g,s,r,h,c,0,j);};
 A::moldura(g,juce::Rectangle<float>(20,TOPO,920,254),10);
 auto onda=[&](const std::vector<float>& o,R r,Colour c,int de,int ate){const float m=r.getCentreY();for(size_t k=0;k<o.size();k++){const int x=r.getX()+int(k)*2;const float h=std::max(.5f,o[k]*r.getHeight()*.5f);g.setColour(x>=de&&x<=ate?c:grey.withAlpha(.3f));g.fillRect(float(x),m-h,1.4f,2*h);}};
 label("REVERSE",{34,78,200,18},12,grey);label("PHRASE",{34,206,200,18},12,grey);
 g.setColour(ink.withAlpha(.10f));g.drawHorizontalLine(pistaSom().getCentreY(),34,926);g.drawHorizontalLine(pistaClip().getCentreY(),34,926);
 if(grava){const float t=v.gravados/float(v.sr);label(String::fromUTF8("Gravando  ")+String(t,1)+" s de "+String(ox::Reverso::MaxS)+String::fromUTF8(" s.  Toque a faixa; clique STOP no fim do trecho."),pistaSom(),17,ink,juce::Justification::centred);
  g.setColour(prisma::tema::erro);g.fillRoundedRectangle(34,float(pistaClip().getCentreY()-4),892*std::min(1.f,t/ox::Reverso::MaxS),8,4);}
 else if(!tem)label(String::fromUTF8("Clique RECORD, toque o trecho da voz e clique STOP. O reverb invertido cresce até a primeira sílaba."),pistaSom(),17,ink,juce::Justification::centred);
 else{onda(ondaSom,pistaSom(),mint.brighter(.2f),0,2000);onda(ondaClip,pistaClip(),gold,xClip(val(RevStart)),xClip(val(RevEnd)));
  if(v.som){const int x=pistaSom().getX()+int(int64_t(pistaSom().getWidth())*v.som->cauda/std::max(1,v.som->n()));g.setColour(ink.withAlpha(.7f));for(int y=pistaSom().getY();y<pistaSom().getBottom();y+=6)g.fillRect(float(x),float(y),1.f,3.f);
   label("PHRASE START",{x>780?x-116:x+6,82,110,14},11,ink,x>780?juce::Justification::centredRight:juce::Justification::centredLeft);
   label(String(v.som->cauda/v.sr,1)+" s",{34,190,80,14},11,grey);const int c=v.cursor;if(c>=0){g.setColour(ink);g.fillRect(float(pistaSom().getX()+int64_t(pistaSom().getWidth())*c/v.som->n()),float(pistaSom().getY()),1.5f,float(pistaSom().getHeight()));}}
  for(int id:{RevStart,RevEnd}){const float x=float(xClip(val(id)));g.setColour(lilas);g.fillRect(x-1,float(pistaClip().getY()),2.f,float(pistaClip().getHeight()));g.fillRoundedRectangle(x-6,float(pistaClip().getCentreY()-11),12,22,4);}}
 const char* n[]={grava?"STOP":"RECORD",v.ouvir>=0?"STOP":"PLAY","SYNC","DRAG WAV","CLEAR","BACK"};const bool aceso[]={grava,v.ouvir>=0,val(RevOn)>.5f,levar,false,false};
 for(int k=0;k<6;k++)prisma::ui::tecla(g,botaoReverso(k),n[k],aceso[k],15);
 label(aviso,{24,386,912,22},13,gold);
 for(int k=0;k<4;k++){const auto r=revKnob(k);const int id=revIds[k];prisma::ui::peca(g,r.withHeight(20),revNomes[k],r.getCentreX()+.5f,r.getY()+72.f,46,norma(id),revCampo(k),fmt(id,val(id)),14);}
}
bool mouseReverso(const MouseEvent& e){auto q=e.getPosition();auto& v=fx.reverso;
 for(int k=0;k<4;k++)if(revKnob(k).contains(q)){const int id=revIds[k];const R c=revCampo(k);
  if(e.mods.isPopupMenu()){prisma::ui::controlMenu(this,fx.par[id],[this,id,c]{number(id,c);});return true;}
  if(e.getNumberOfClicks()==2){change(id,spec[id].def);return true;}
  if(c.contains(q))digita=100+k;inicio=norma(id);drag=id;solto=false;return true;}
 if(e.mods.isPopupMenu())return true;
 if(v.clip.n()&&!v.gravando&&pistaClip().expanded(8,0).contains(q)){const int a=abs(q.x-xClip(val(RevStart))),b=abs(q.x-xClip(val(RevEnd)));if(e.getNumberOfClicks()==2){put(RevStart,0);put(RevEnd,100);}else alca=a<=b?RevStart:RevEnd;return true;}
 for(int k=0;k<6;k++)if(botaoReverso(k).contains(q)){
  if(k==0){if(v.gravando)paraGravacao();else{v.comeca();aviso={};}}
  if(k==1){if(v.ouvir>=0)v.ouvir=-1;else if(v.som)v.ouvir=0;}
  if(k==2)put(RevOn,1-val(RevOn));
  if(k==3){if(v.som){levar=true;aviso=String::fromUTF8("Segure e arraste DRAG WAV até a faixa do projeto.");}else aviso=String::fromUTF8("Grave um trecho primeiro.");}
  if(k==4){fx.limpaReverso();aviso={};}
  if(k==5)reversa=false;
  return true;}
 return true;}
void arrastaReverso(const MouseEvent& e){
 if(alca){float x=jlimit(0.f,100.f,100.f*(e.x-pistaClip().getX())/pistaClip().getWidth());put(alca,alca==RevStart?std::min(x,val(RevEnd)-1):std::max(x,val(RevStart)+1));return;}
 if(levar&&e.getDistanceFromDragStart()>6){levar=false;
#ifndef PRISMA_PREVIEW
  const auto f=File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("Prisma").getChildFile("Reverse").getChildFile("Reverse_"+juce::Time::getCurrentTime().formatted("%Y%m%d_%H%M%S")+".wav");
  bool ok;{const juce::ScopedLock l(fx.travaReverso);ok=fx.reverso.exporta(f,std::pow(10.f,val(RevLevel)*.05f));}
  if(ok){aviso=String::fromUTF8("WAV salvo em Documentos\\Prisma\\Reverse.");DragAndDropContainer::performExternalDragDropOfFiles({f.getFullPathName()},false,this);}else aviso=String::fromUTF8("Não consegui salvar o WAV em Documentos\\Prisma\\Reverse.");
#endif
 }}
String dicaReversa(Point<int> q){auto u=[](const char*t){return String::fromUTF8(t);};
 const char* b[]={"Record\nGrava o que passa pela faixa, até 12 s. O silêncio do começo e do fim sai sozinho.","Play\nOuve só o reverb invertido, sem depender da música.","Sync\nAceso: o crescendo toca no tempo da música e termina na primeira sílaba. Precisa que o host informe a posição.",
  "Drag WAV\nSegure e arraste até uma faixa: o resultado entra como áudio.","Clear\nApaga o trecho gravado neste plugin.","Back\nVolta à tela do Reverb. O trecho continua guardado no projeto."};
 for(int k=0;k<6;k++)if(botaoReverso(k).contains(q))return u(b[k]);
 for(int k=0;k<4;k++)if(revKnob(k).contains(q))return explain(revIds[k])+"\n"+prisma::ui::usage();
 if(pistaClip().contains(q))return u("Phrase\nArraste as duas alças para escolher o pedaço usado. Duplo clique: trecho inteiro.");
 if(pistaSom().contains(q))return u("Reverse\nO reverb invertido. A linha pontilhada é a primeira sílaba.");return {};}
