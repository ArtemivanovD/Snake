#include "Game.h"
#include <cstring>
int main(int argc,char** argv){
    if(argc==2&&std::strcmp(argv[1],"--test")==0)return tests();
    return play();
}
