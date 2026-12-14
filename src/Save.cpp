#define NOMINMAX
#include <windows.h>
#include <fstream>
#include <filesystem>
#include "Game.h"
namespace {
std::filesystem::path path(bool test){
    wchar_t file[MAX_PATH]{};
    DWORD size=GetModuleFileNameW(nullptr,file,MAX_PATH);
    auto folder=size && size<MAX_PATH ? std::filesystem::path(file).parent_path() : std::filesystem::path(L".");
    return folder/(test?L"SnakeDepths-test.sav":L"SnakeDepths.sav");
}
// В сохранение входят только постоянные изменения мира и координаты гнезда.
struct Record {
    int version,x,y,known,active,keys,skills,deaths;
    std::array<unsigned char,N> seen,cleared;
    unsigned hash;
};
unsigned checksum(const Record& r){
    unsigned hash=2166136261u;
    auto data=reinterpret_cast<const unsigned char*>(&r);
    for(size_t i=0;i<offsetof(Record,hash);i++)hash=(hash^data[i])*16777619u;
    return hash;
}
}
bool Game::save(bool test) const{
    Record r{2,spawn.x,spawn.y,known,active,keys,skills,death,seen,{},0};
    for(int i=0;i<N;i++)r.cleared[i]=map.cells[i]=='.';
    r.hash=checksum(r);
    auto file=path(test),tmp=file;tmp+=L".tmp";
    std::ofstream out(tmp,std::ios::binary);
    out.write(reinterpret_cast<const char*>(&r),sizeof r);out.close();
    return out.good()&&MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING);
}
bool Game::load(bool test){
    Record r{};
    std::ifstream in(path(test),std::ios::binary);
    if(!in.read(reinterpret_cast<char*>(&r),sizeof r)||(r.version!=1&&r.version!=2)||r.hash!=checksum(r))return false;
    in.close();
    if(test)DeleteFileW(path(true).c_str());
    World clean;
    if(r.version==1){
        if((r.x==80&&r.y==50)||r.y==25){r.x=80;r.y=52;}
        r.known&=7;r.active&=7;r.skills&=3;
        for(int i=0;i<N;i++)if(clean.cells[i]=='#'){r.cleared[i]=0;r.seen[i]=0;}
    }
    if(clean.at({r.x,r.y})!='S'||(r.known&~7)||(r.active&~r.known)||(r.keys&~7)||(r.skills&~3)||r.deaths<0)return false;
    for(int i=0;i<N;i++)if(r.cleared[i]){
        if(std::string(".*ABCQF+$012").find(clean.cells[i])==std::string::npos)return false;
        clean.cells[i]='.';
    }
    map=clean;seen=r.seen;known=r.known;active=r.active;skills=r.skills;
    keys=r.keys;spawn={r.x,r.y};death=r.deaths;respawn();msg=L"Возвращение в гнездо.";
    return true;
}
