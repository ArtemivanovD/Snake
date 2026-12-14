#include <cmath>
#define NOMINMAX
#include <windows.h>
#include "Game.h"
using std::to_wstring;
namespace {
struct Screen {
    HANDLE out=GetStdHandle(STD_OUTPUT_HANDLE),in=GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode=0;
    CONSOLE_CURSOR_INFO old{};
    int w=0,h=0;
    SMALL_RECT rect{};
    std::vector<CHAR_INFO> buf;
    Screen(){
        GetConsoleMode(in,&mode);SetConsoleMode(in,ENABLE_EXTENDED_FLAGS|ENABLE_WINDOW_INPUT);
        GetConsoleCursorInfo(out,&old);CONSOLE_CURSOR_INFO hide{10,FALSE};SetConsoleCursorInfo(out,&hide);
    }
    ~Screen(){SetConsoleMode(in,mode);SetConsoleCursorInfo(out,&old);}
    bool clear(){
        CONSOLE_SCREEN_BUFFER_INFO info{};
        if(!GetConsoleScreenBufferInfo(out,&info))return false;
        rect=info.srWindow;w=rect.Right-rect.Left+1;h=rect.Bottom-rect.Top+1;
        CHAR_INFO blank{};blank.Char.UnicodeChar=' ';buf.assign(w*h,blank);return true;
    }
    void put(int x,int y,wchar_t c,int color){
        if(x>=0&&y>=0&&x<w&&y<h){auto& b=buf[y*w+x];b.Char.UnicodeChar=c;b.Attributes=(WORD)color;}
    }
    void text(int x,int y,const wstring& s,int color=7){for(auto c:s)put(x++,y,c,color);}
    void center(int y,const wstring& s,int color=7){text((w-(int)s.size())/2,y,s,color);}
    void show(){WriteConsoleOutputW(out,buf.data(),{(SHORT)w,(SHORT)h},{0,0},&rect);}
};
int tint(char c){
    if(c=='%')return 12;
    if(c=='#')return 7;
    if(c=='.')return 8;
    if(c=='~')return 10;
    if(c=='^'||c=='X'||c=='$')return 12;
    if(c=='*'||(c>='A'&&c<='C'))return 14;
    if(c>='0'&&c<='2')return 13;
    return 11;
}
// Подпись и символ одинаковы в поле зрения и на карте.
wchar_t icon(char c){
    switch(c){
    case 'S':return L'⌂';
    case 'A':case 'B':case 'C':return L'K';
    case 'Q':case 'F':return L'+';
    case '+':return L']';
    case 'v':return L'↓';
    case '<':return L'←';
    default:return c;
    }
}
wstring describe(char c){
    if(c>='0'&&c<='2')return wstring(L"Перк «")+perks[c-'0'].name+L"»";
    switch(c){
    case '#':return L"Стена";
    case '.':return L"Пол";
    case 'S':return L"Гнездо для сохранения";
    case 'A':case 'B':case 'C':return L"Ключ";
    case 'Q':return L"Линька";
    case '%':return L"Бомба";
    case 'F':return L"Вспышка света";
    case '*':return L"Еда (+1 к длине)";
    case '&':return L"Источник роста";
    case '?':return L"Надпись";
    case '|':return L"Лаз для длины до 5";
    case '$':return L"Дверь за 3 сегмента";
    case '=':return L"Нажимная плита";
    case '+':return L"Дверь с двумя плитами";
    case '~':return L"Химические отходы";
    case '^':return L"Выдвижные шипы";
    case 'v':case '<':return L"Течение";
    default:return L"";
    }
}
wstring action(const Game& g){
    switch(g.map.at(g.head())){
    case '%':return g.keys==7?L"[E] Взорвать завод":L"[E] Проверить замок";
    case 'S':return L"[E] Сохранить в гнезде";
    case '&':return g.length()<9?L"[E] Вырасти до 9":L"Источник даёт до 9 сегментов";
    default:return L"";
    }
}
// Стрелка располагается в темноте с нужной стороны экрана.
void arrowHint(Screen& s,const Game& g,int pulse){
    if(!g.guide)return;
    bool side=g.guide=='<'||g.guide=='>';
    int x=side?(g.guide=='<'?6:s.w-7):s.w/2;
    int y=side?(s.h-3)/2:(g.guide=='^'?3:s.h-6);
    int color=g.keys==7?(pulse?12:14):(pulse?14:6);
    // Если свет доходит до края окна, отводим указатель в свободную полосу.
    auto freeArea=[&](int cx){
        for(int j=y-1;j<=y+1;j++)for(int i=cx-4;i<=cx+4;i++)
            if(s.buf[j*s.w+i].Char.UnicodeChar!=' ')return false;
        return true;
    };
    if(!freeArea(x))x=g.guide=='>'?s.w-6:5;
    if(!freeArea(x)){s.put(s.w-2,1,wchar_t(g.guide),color);return;}
    const wchar_t* shape[4][3]={
        {L"  /      ",L"<<=======",L"  \\      "},
        {L"      \\  ",L"=======>>",L"      /  "},
        {L"    ^    ",L"  / | \\  ",L" /  |  \\ "},
        {L" \\  |  / ",L"  \\ | /  ",L"    v    "}
    };
    int i=g.guide=='<'?0:g.guide=='>'?1:g.guide=='^'?2:3;
    for(int j=0;j<3;j++)s.text(x-4,y-1+j,shape[i][j],color);
}
void explosion(Screen& s,const Game& g,int ms){
    // Общий план всей карты. Волна стирает комнаты от центра к краям.
    int w=std::min(W,s.w-4),h=std::min(H,s.h-5);
    int radius=(ms-1500)*110/2500;
    for(int j=0;j<h;j++)for(int i=0;i<w;i++){
        int x=i*W/w,y=j*H/h;
        bool floor=false;
        for(int b=y;b<(j+1)*H/h;b++)for(int a=x;a<(i+1)*W/w;a++)
            if(g.map.at({a,b})!='#')floor=true;
        int dx=x-80,dy=y-50;
        int dist=int(std::sqrt(double(dx*dx+dy*dy)));
        int noise=(x*17+y*31+ms/50)%7;
        int lag=radius-dist+noise-3;
        wchar_t c=floor?L'·':' ';int color=8;
        if(ms<1500&&i==w/2&&j==h/2){c='%';color=12;}
        else if(ms>=1500&&lag>=0){
            if(lag>12)continue;
            c=L".:*+*#@"[noise];color=lag<3?15:lag<8?14:12;
        }
        s.put((s.w-w)/2+i,(s.h-h)/2+j,c,color);
    }
    if(ms<1500)s.center(0,L"Ключи приняты     "+to_wstring(3-ms/500),14);
    else s.center(0,L"Завод разрушается",12);
}
void field(Screen& s,const Game& g,int pulse,int fold){
    auto a=g.head();int cx=s.w/2,cy=(s.h-3)/2;
    wstring nearby;int best=1000;
    for(int y=2;y<s.h-4;y++)for(int x=cx%2;x<s.w;x+=2){
        Point p{a.x+(x-cx)/2,a.y+y-cy};
        if(!inside(p))continue;
        int l=g.light[indexOf(p)];if(!l)continue;
        char c=g.map.at(p);
        int color=l<=2?8:tint(c);
        int distance=abs(p.x-a.x)+abs(p.y-a.y);
        if(distance && distance<best && c!='#' && c!='.' &&
           std::find(g.body.begin(),g.body.end(),p)==g.body.end()){
            nearby=wstring(1,icon(c))+L" "+describe(c);
            best=distance;
        }
        if(c=='*'&&pulse)color=6;
        if(c=='^'&&g.turn%6>=3){color=8;c='_';}
        if(c=='&'&&pulse)color=3;
        s.put(x,y,icon(c),color);
    }
    auto draw=[&](Point p,wchar_t c,int color){
        int y=cy+p.y-a.y;
        if(y>=2&&y<s.h-4)s.put(cx+(p.x-a.x)*2,y,c,color);
    };
    if(g.remains&&g.light[indexOf(g.shed)])draw(g.shed,'o',6);
    for(auto e:g.map.enemies)if(e.kind&&g.light[indexOf(e.p)])draw(e.p,e.kind,12);
    for(int i=g.length()-1;i>0;i--){
        Point p=g.body[i];
        if(g.light[indexOf(p)]&&i*6<=(6-fold)*g.length())draw(p,(pulse+i)%3?'o':'O',10);
    }
    draw(a,'@',g.invul&&pulse?10:15);
    if(fold){s.put(cx-1,cy,'(',10);s.put(cx+1,cy,')',10);}
    if(!fold)arrowHint(s,g,pulse);
    s.text(2,0,wstring(g.map.zone(a))+L"    Длина "+to_wstring(g.length())+L"/18    Перки "+to_wstring(g.used())+L"/"+to_wstring(g.slots())+L"    Ключи "+to_wstring(g.count())+L"/3",11);
    wstring skills;
    if(g.skills&1)skills+=g.length()>3?L"[Q] Линька   ":L"Мин. длина   ";
    if(g.skills&2)skills+=g.echo?L"Свет ещё "+to_wstring(g.echo)+L" х.   ":
        g.cool?L"Свет через "+to_wstring(g.cool)+L" х.   ":L"[F] Свет   ";
    if(g.has(1))skills+=L"[Shift] Бег";
    s.text(2,1,skills,10);
    if(!g.guide&&g.map.at(a)!='%')s.text(2,s.h-4,L"Путь перекрыт. [R] Вернуться к гнезду",14);
    else s.text(2,s.h-4,g.msg.empty()?(g.keys==7?L"Вернись к бомбе % в центре и нажми [E]":L"Следуй за стрелкой к ключу K"):g.msg,14);
    s.text(2,s.h-3,action(g),10);
    if(!nearby.empty())s.text(33,s.h-3,L"Рядом  "+nearby,11);
    s.text(2,s.h-2,L"[WASD / стрелки] Движение   [C] Карта   [Tab] Перки",15);
    s.text(2,s.h-1,L"[R] К гнезду   [H] Справка   [Esc] Пауза",7);
}
void atlas(Screen& s,const Game& g,Point cursor,bool inventory){
    if(inventory){
        s.text(2,0,L"ПЕРКИ    [Tab] Карта    [C / Esc] В игру",11);
        s.text(2,2,L"Занято "+to_wstring(g.used())+L" из "+to_wstring(g.slots())+L" мест    Каждые 3 сегмента дают одно место",14);
        s.text(2,3,L"Перк                       Места    Эффект",7);
        for(int i=0;i<3;i++){
            int y=4+i;
            if(!(g.known&(1<<i))){s.text(2,y,L"    Не найден",8);continue;}
            s.text(2,y,L"["+to_wstring(i)+L"] "+perks[i].name,g.has(i)?10:15);
            s.text(20,y,g.has(i)?L"ВКЛ":L"выкл",g.has(i)?10:7);
            s.text(29,y,to_wstring(perks[i].cost)+L"        "+perks[i].hint);
        }
        s.text(2,s.h-4,g.msg,14);
        s.text(2,s.h-2,g.known?L"[0–2] Нажми номер найденного перка, чтобы включить или снять":L"Найди цифру на заводе и пройди через неё.",15);
        return;
    }
    s.text(2,0,L"КАРТА    [Tab] Перки    [C / Esc] В игру",11);
    s.text(2,1,L"@ Вы    · Путь    ⌂ Гнездо    ! Метка    K Ключ   % Бомба   # Стена",7);
    int cx=s.w/2,cy=(s.h-2)/2;
    int v=g.seen[indexOf(cursor)];
    wstring label=L"Не исследовано";
    for(int y=3;y<s.h-4;y++)for(int x=0;x<s.w;x++){
        Point p{cursor.x+x-cx,cursor.y+y-cy};
        if(!inside(p))continue;
        int seen=g.seen[indexOf(p)];if(!seen)continue;
        char c=g.map.at(p);
        wchar_t glyph=icon(c);int color=c=='#'?8:tint(c);
        if(c=='.'){glyph=seen&2?L'·':L'.';color=seen&2?10:8;}
        if(seen&4){glyph='!';color=13;}
        if(p==g.head()){glyph='@';color=15;}
        if(p==cursor){
            label=(p==g.head()?L"Вы здесь / ":L"")+describe(c);
            if(seen&4)label+=L" / Метка";
        }
        s.put(x,y,glyph,color);
    }
    s.buf[cy*s.w+cx].Attributes=224;
    s.text(2,s.h-4,L"Под курсором   "+label,14);
    s.text(2,s.h-3,L"Координаты: X = " +
        std::to_wstring(cursor.x) +
        L"   Y = " +
        std::to_wstring(cursor.y),11);
    s.text(2,s.h-2,L"[Стрелки / WASD] Обзор    [Enter] К змейке   [Esc] В игру",15);
    s.text(2,s.h-1,!v?L"Метки доступны на исследованных клетках":v&4?L"[M] Убрать метку":L"[M] Поставить метку",13);
}
void title(Screen& s,const wstring& name,int pulse,int offset=0){
    int y=s.h/2+offset;
    s.center(y-6,L".     *                 .        *     .",8);
    s.center(y-4,pulse?L"o O o o O o o @   *":L"O o o O o o O @   +",10);
    s.center(y-2,name,pulse?15:11);
}
void help(Screen& s){
    const wchar_t* lines[]={
      L"Собери три ключа K. Вернись к % в центре и нажми [E].",
      L"@ змейка    o хвост    . пол    # стена    ? надпись",
      L"* еда    ⌂ гнездо    & источник роста    + способность",
      L"Цифры дают перки. Пройди по предмету, чтобы забрать его.",
      L"| длина до 5    % бомба    $ плата 3    = плиты для двери ]",
      L"~ отходы    ^ шипы (_ безопасно)    ← ↓ течение",
      L"Красные буквы — враги. При длине 3 следующий удар смертелен.",
      L"[WASD / стрелки] Ход    [E] Сохранить в ⌂ или выпить у &",
      L"[C] Карта    [Tab] Перки    [R] Возврат в гнездо с длиной 5",
      L"После находки + доступны соответствующие способности",
      L"[Q] Сброс хвоста    [F] Свет",
      L"[Shift] Ускорение с перком «Мышцы»",
      L"[H / Esc] Вернуться в игру"};
    int y=s.h/2-7;for(auto line:lines){s.center(y,line,y%2?7:11);++y;}
}
Point direction(int k){
    if(k=='A'||k==VK_LEFT)return {-1,0};
    if(k=='D'||k==VK_RIGHT)return {1,0};
    if(k=='W'||k==VK_UP)return {0,-1};
    if(k=='S'||k==VK_DOWN)return {0,1};
    return {0,0};
}
}
int play(){
    Screen s;Game g;
    enum Mode{Menu,Run,Map,Pause,Help,Blast,End};
    Mode mode=Menu;
    bool saved=g.load(),bag=false,shift=false,down[256]{};
    Point cursor{};int held=0,fold=0,sign=0;
    ULONGLONG next=0,frame=0,start=0;
    while(true){
        auto now=GetTickCount64();
        if(now>=frame){
            frame=now+40;
            if(!s.clear())return 1;
            int y=s.h/2,pulse=(int)(now/360%2);
            if(s.w<70||s.h<20)s.center(y,L"Увеличь окно до 70 x 20",14);
            else if(mode==Menu){
                title(s,L"S N A K E   /   D E P T H S",pulse,-3);
                s.center(y-3,L"Я попросил лучшего друга перестать сливать отходы",7);
                s.center(y-2,L"с его химзавода в реку. Он сказал, что рыба и раньше светилась.",7);
                s.center(y-1,L"В общем, мы собрали робозмею и отправили её на завод.",7);
                s.center(y+1,L"Пора решить вопрос с загрязнением раз и навсегда.",14);
                s.center(y+2,L"Собери 3 ключа K, вернись к бомбе % в центре и нажми [E].",15);
                s.center(y+5,L"[1]   Новая игра",10);
                if(saved)s.center(y+6,L"[2]   Продолжить",11);
                s.center(y+8,L"[Esc]   Выход",7);
            }else if(mode==Help)help(s);
            else if(mode==Pause){
                title(s,L"П А У З А",pulse);
                s.center(y+1,L"[Esc]   Продолжить");
                s.center(y+3,L"[Enter]   Сохранить у гнезда и выйти",10);
                s.center(y+5,L"[X]   Выйти без записи",8);
                if(g.msg==L"Не удалось записать сохранение.")s.center(y+7,g.msg,14);
            }else if(mode==Blast){
                int elapsed=int(now-start);
                explosion(s,g,elapsed);
                if(elapsed>=4400)mode=End;
            }else if(mode==End){
                title(s,g.won?L"П О Б Е Д А":L"G A M E   O V E R",pulse);
                s.center(y+1,g.msg,14);
                s.center(y+3,L"Ключи "+to_wstring(g.count())+L"/3     Гибели "+to_wstring(g.death));
                if(g.won){
                    s.center(y+5,L"«Стоп... А друг не был в это время в здании??»",15);
                    s.center(y+7,L"[Enter]   Завершить игру",10);
                }
            }else if(mode==Map)atlas(s,g,cursor,bag);
            else field(s,g,pulse,fold);
            s.show();
            if(sign){
                fold+=sign;
                if(fold==6){mode=Map;sign=0;}
                if(!fold)sign=0;
            }
        }
        DWORD count=0;
        if(!GetNumberOfConsoleInputEvents(s.in,&count))return 1;
        while(count--){
            INPUT_RECORD r{};DWORD got;
            if(!ReadConsoleInputW(s.in,&r,1,&got))return 1;
            if(r.EventType==FOCUS_EVENT&&!r.Event.FocusEvent.bSetFocus){
                held=0;shift=false;std::fill_n(down,256,false);continue;
            }
            if(r.EventType!=KEY_EVENT)continue;
            auto e=r.Event.KeyEvent;int k=e.wVirtualKeyCode;
            // Псевдотерминал может передать только символ, без кода клавиши.
            bool physical=e.wVirtualScanCode!=0;
            wchar_t ch=e.uChar.UnicodeChar;
            if(!physical||!k||k==VK_PACKET){
                if(ch>=L'a'&&ch<=L'z')k=ch-L'a'+'A';
                else if((ch>=L'A'&&ch<=L'Z')||(ch>=L'0'&&ch<=L'9')||ch==9||ch==13||ch==27||ch==32)k=ch;
            }
            if(ch){
                const wstring ru=L"йцукенгшщзхъфывапролджэячсмитьбю";
                const wstring en=L"QWERTYUIOP[]ASDFGHJKL;'ZXCVBNM,.";
                auto pos=ru.find(ch>=L'А'&&ch<=L'Я'?wchar_t(ch+32):ch);
                if(pos!=wstring::npos)k=en[pos];
            }
            if(k>=VK_NUMPAD0&&k<=VK_NUMPAD9)k='0'+k-VK_NUMPAD0;
            if(k>=256)continue;
            shift=(e.dwControlKeyState&SHIFT_PRESSED)!=0;
            if(!e.bKeyDown){down[k]=false;if(held==k)held=0;continue;}
            if(!physical)down[k]=false;
            if(sign>0 && k==VK_TAB && !down[k]){bag=!bag;down[k]=true;continue;}
            if((down[k]&&mode!=Map)||sign)continue;
            if(down[k]&&mode==Map&&direction(k)==Point{0,0})continue;
            down[k]=true;Point d=direction(k);bool arrow=d.x||d.y;
            if(s.w<70||s.h<20){if(k==27)return 0;continue;}
            if(mode==Blast)continue;
            if(mode==Menu){
                if(k==27)return 0;
                if(k=='1'){g=Game();mode=Run;}
                if(k=='2'&&saved)mode=Run;
            }else if(mode==Pause){
                if(k==27)mode=Run;
                if(k=='X')return 0;
                if(k==13){if(g.save())return 0;g.msg=L"Не удалось записать сохранение.";}
            }else if(mode==Help){if(k=='H'||k==27)mode=Run;}
            else if(mode==End){
                if(k==13){if(g.won)return 0;g.act(13);mode=Run;}
            }else if(mode==Map){
                if(k=='C'||k==27){mode=Run;sign=-1;fold=6;g.msg.clear();}
                else if(k==9){bag=!bag;g.msg.clear();}
                else if(!bag&&k==13)cursor=g.head();
                else if(bag&&k>='0'&&k<='2')g.toggle(k-'0');
                else if(!bag&&arrow&&inside(cursor+d))cursor=cursor+d;
                else if(!bag&&k=='M'&&g.seen[indexOf(cursor)])g.seen[indexOf(cursor)]^=4;
            }else{
                if(k==27)mode=Pause;
                else if(k=='H')mode=Help;
                else if(k=='C'||k==9){cursor=g.head();bag=k==9;g.msg.clear();sign=1;}
                else if(arrow){held=physical?k:0;next=now+205;int previous=g.keys;
                    if(!g.move(d,shift&&g.has(1))||previous!=g.keys||g.map.at(g.head())=='&'||(g.keys==7&&g.map.at(g.head())=='%'))held=0;}
                else if(k=='E'&&g.map.at(g.head())=='S')g.msg=g.save()?L"Игра сохранена.":L"Ошибка записи.";
                else if(k=='E' && action(g).empty())g.msg=L"Для [E] встань на ⌂, & или %.";
                else if(k=='E' && g.map.at(g.head())=='&' && g.length()>=9)g.msg=L"Длина уже 9 или больше.";
                else g.act(k);
                if(g.won){mode=Blast;start=now;}
                else if(g.dead)mode=End;
                if(mode!=Run||sign)held=0;
            }
        }
        if(held&&now>=next&&s.w>=70&&s.h>=20){
            bool fast=shift&&g.has(1);next=now+(fast?65:125);
            int previous=g.keys;
            if(!g.move(direction(held),fast)||g.keys!=previous||
               g.map.at(g.head())=='&'||(g.keys==7&&g.map.at(g.head())=='%'))held=0;
            if(g.dead||g.won){held=0;mode=End;}
        }
        Sleep(8);
    }
}
