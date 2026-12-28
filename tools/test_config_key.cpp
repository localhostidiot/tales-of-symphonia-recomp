// Synthetic config-cache identity test: no DOL data.
#include "a64_translate.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
int main(int argc, char** argv) {
    assert(argc==2);
    std::string path=argv[1],error;
    auto key=[&](bool exact){
        std::vector<std::uint8_t> out{1,2,3};
        assert(gcbe::append_config_key(path,exact,true,out,error));
        return out;
    };
    {std::ofstream f(path);f<<"# synthetic boundary A\n";}
    auto old=key(true);
    assert(key(true)==old);
    assert(key(false)!=old);
    {std::ofstream f(path);f<<"# synthetic boundary B\n";}
    assert(key(true)!=old);
    std::remove(path.c_str());
    std::vector<std::uint8_t> missing;
    assert(!gcbe::append_config_key(path,true,true,missing,error));
    puts("Config identity test passed: content, exact policy and missing config");
}
