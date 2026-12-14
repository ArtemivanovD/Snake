#include "Game.h"
#include <cmath>
const Perk perks[3]={
 {L"Светлячок",L"Радиус света +3",1},
 {L"Мышцы",L"Удерживай Shift для бега",1},
 {L"Чешуя",L"Щит раз в 25 ходов",2}
};
Game::Game(){respawn();}
int Game::used() const{
    int n=0;for(int i=0;i<3;i++) if(has(i)) n+=perks[i].cost;
    return n;
}
void Game::fit(){
    for(int i=2;used()>slots() && i>=0;i--)active &= ~(1<<i);
}
void Game::toggle(int i){
    if(!(known&(1<<i))){msg=L"Этот перк ещё не найден.";return;}
    if(!has(i) && used()+perks[i].cost>slots()){msg=L"Мало мест. Сними другой перк.";return;}
    active^=1<<i;msg=has(i)?L"Перк включён":L"Перк снят";look();
}
void Game::respawn(){
    body.clear();dir={-1,0};
    for(int i=0;i<5;i++)body.push_back({spawn.x+i,spawn.y});
    dead=false;growth=echo=cool=remains=shield=0;invul=5;fit();look();
}
// Поиск в ширину запоминает первый шаг на пути к ближайшей цели.
void Game::route(){
    guide=0;
    if(keys==7&&map.at(head())=='%')return;
    std::array<char,N> first{};
    std::deque<Point> queue{head()};
    first[indexOf(head())]='.';
    const Point offsets[]={{-1,0},{1,0},{0,-1},{0,1}};
    while(!queue.empty()){
        Point p=queue.front();queue.pop_front();
        char tile=map.at(p);
        if(keys==7?tile=='%':(tile>='A'&&tile<='C')){
            guide=first[indexOf(p)];return;
        }
        for(int i=0;i<4;i++){
            Point q=p+offsets[i];
            char t=map.at(q);
            if(t=='#'||first[indexOf(q)])continue;
            if(t=='$'&&length()<6)continue;
            if(t=='|'&&length()>5&&!(skills&1))continue;
            if(std::find(body.begin(),body.end()-1,q)!=body.end()-1)continue;
            first[indexOf(q)]=p==head()?"<>^v"[i]:first[indexOf(p)];
            queue.push_back(q);
        }
    }
}
void Game::look(){
    route();
    light.fill(0);
    int radius=6+3*has(0)+(echo?6:0);
    Point a=head();
    // Проверяем линию до каждой клетки, включая видимую сторону стены.
    for(int y=-radius;y<=radius;y++)for(int x=-radius;x<=radius;x++){
        Point end=a+Point{x,y};
        if(!inside(end)||x*x+y*y>radius*radius)continue;
        int n=std::max(abs(x),abs(y));bool clear=true;
        for(int k=1;k<n;k++){
            Point q=a+Point{(int)std::round(double(x*k)/n),(int)std::round(double(y*k)/n)};
            char t=map.at(q);
            if(std::string("#X+:|$").find(t)!=std::string::npos){clear=false;break;}
        }
        if(clear){
            light[indexOf(end)]=(unsigned char)(1+radius-(int)std::sqrt(x*x+y*y));
            seen[indexOf(end)]|=1;
        }
    }
    seen[indexOf(a)]|=2;
}
void Game::hit(){
    if(invul)return;
    if(has(2)&&!shield){shield=25;invul=3;msg=L"Чешуя выдержала удар.";return;}
    invul=5;msg=L"Урон! Потерян сегмент.";
    if(length()==3){dead=true;death++;msg=L"Змейка погибла. Enter — к последнему гнезду.";return;}
    body.pop_back();fit();
}
void Game::tick(bool fast){
    ++turn;
    for(int* t:{&invul,&shield,&cool,&echo,&remains}) if(*t>0)--*t;
    for(auto& e:map.enemies){
        if(!e.kind)continue;
        bool touched=e.p==head();
        if(turn%2==0 || (fast&&e.kind=='b')){
            if(e.steps==e.range){e.dir={-e.dir.x,-e.dir.y};e.steps=0;}
            e.p=e.p+e.dir;e.steps++;
        }
        if(touched||std::find(body.begin(),body.end(),e.p)!=body.end()){
            hit();
        }
    }
}
bool Game::move(Point d,bool fast){
    if(dead||won)return false;
    Point p=head()+d;
    char t=map.at(p);
    if(t=='#'){msg=L"Стена. R — вернуться к гнезду.";return false;}
    if(t=='|'&&length()>5){msg=L"Лаз до 5 сегментов. Нужна линька [Q].";return false;}
    if(t=='$'&&length()<6){msg=L"Цена прохода 3 сегмента. Нужна длина 6.";return false;}
    if(t=='+'){
        auto pressed=[&](Point q){return (remains&&shed==q)||std::find(body.begin(),body.end(),q)!=body.end();};
        if(!pressed({105,50})||!pressed({109,50})){msg=L"Удержи оба = телом. Нужна длина 6. Источник & рядом.";return false;}
    }
    bool eat=t=='*' && length()<18;
    bool grow=(eat||growth>0)&&length()<18;
    auto end=body.end()-(grow?0:1);
    if(std::find(body.begin(),end,p)!=end){msg=L"Путь перекрыт телом. [R] Вернуться к гнезду.";return false;}
    if(turn>=noticeUntil)msg.clear();dir=d;body.push_front(p);
    if(!grow)body.pop_back();
    else if(eat){map.tile(p)='.';msg=L"Пища. Длина +1.";}
    else --growth;
    if(length()==18)growth=0;
    if(t=='+'||t=='$'){
        if(t=='$')for(int i=0;i<3;i++)body.pop_back();
        map.tile(p)='.';fit();msg=L"Дверь открыта навсегда.";
    }
    if(t>='A'&&t<='C'){
        keys|=1<<(t-'A');map.tile(p)='.';
        msg=keys==7?L"Все ключи собраны! Вернись к % в центре.":L"Ключ найден! Следуй за стрелкой к следующему.";
    }
    if(t=='Q'||t=='F'){
        skills|=t=='Q'?1:2;map.tile(p)='.';
        msg=t=='Q'?L"[Q] Сброс хвоста. Минимум 3 сегмента.":L"[F] Вспышка на 8 ходов.";
    }
    if(t>='0'&&t<='2'){
        int i=t-'0';known|=1<<i;map.tile(p)='.';
        if(used()+perks[i].cost<=slots())active|=1<<i;
        msg=wstring(L"Найден перк «")+perks[i].name+L"». [Tab] Перки.";
    }
    if(t=='S'){spawn=p;msg=L"Гнездо. [R] Вернуться сюда с длиной 5.";}
    if(t=='&')msg=L"Источник роста. Длина увеличивается при движении.";
    if(t=='?')msg=p.x==102?L"Проведи хвост через оба контакта =.":L"Собери 3 ключа K. На бомбе % нажми [E].";
    if(t=='%')msg=keys==7?L"[E] Взорвать завод":L"Бомба заблокирована. Нужны все три ключа K.";
    if(t=='=')msg=L"Контакт. Дотянись до двери, удерживая оба =.";
    if(t=='~')hit();
    if(t=='^'&&turn%6<3)hit();
    if(t!='.' && t!='v' && t!='<')noticeUntil=turn+10;
    if(!dead)tick(fast);
    if(length()+growth>18)growth=18-length();
    look();
    if(!dead&&(t=='v'||t=='<')&&!fast)move(t=='v'?Point{0,1}:Point{-1,0},true);
    return true;
}
void Game::act(int key){
    if(key=='R'||(dead&&key==13)){respawn();msg=L"Возвращение в гнездо.";return;}
    if(dead||won)return;
    if(key=='Q'){
        if(!(skills&1))msg=L"Найди + к западу от старта.";
        else if(length()==3)msg=L"Осталось три сегмента.";
        else {shed=body.back();body.pop_back();growth=0;remains=12;fit();msg=L"Линька. Хвост останется на 12 ходов.";tick(false);}
    }
    if(key=='F'){
        if(!(skills&2))msg=L"Ищи + в коллекторах.";
        else if(!cool){echo=8;cool=24;msg=L"Эхолокация. Радиус света +6.";}
        else msg=L"Перезарядка F, ходов осталось "+std::to_wstring(cool);
    }
    if(key=='E'&&map.at(head())=='%'){
        if(keys==7){won=true;msg=L"Завод уничтожен. Рыба может спать без света.";}
        else msg=L"Не хватает ключей: "+std::to_wstring(3-count());
        return;
    }
    if(key=='E'&&map.at(head())=='&'){growth=std::max(0,9-length());msg=L"Источник наполняет тело при движении.";}
    look();
}
