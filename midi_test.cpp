#include "../Source/Midi.hpp"
#include <cassert>
#include <fstream>
int main(int argc,char** argv){auto m=pm::demo();auto data=pm::encode(m);assert(data.size()>50&&data[0]=='M'&&data[13]==0xe0);std::ofstream f(argc>1?argv[1]:"demo.mid",std::ios::binary);f.write(reinterpret_cast<const char*>(data.data()),data.size());assert(f.good());m.notes[0].pitch=128;try{pm::encode(m);return 1;}catch(const std::runtime_error&){}return 0;}
