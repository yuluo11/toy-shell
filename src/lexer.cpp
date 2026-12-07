#include "toysh/lexer.hpp"

#include <sstream>
#include <utility>

namespace toysh{
    //补空格
    std::vector<std::string> tokenize(const std::string& line){
       std::string space_line;

        for(std::size_t i=0;i<line.size();i++){
            if(line[i]=='>' && i+1<line.size() &&line[i+1]=='>'){
                space_line+=" >> ";
                ++i;
            }else if(line[i]=='>'||line[i]=='<'||line[i]=='|'||line[i]=='&'){
                space_line+=' ';
                space_line+=line[i];
                space_line+=' ';
            }else{
                space_line+=line[i];
            }
        }
        
        std::istringstream is(space_line);
        std::vector<std::string> tokens;
        std::string token;

        //分词
        for(std::string word;is>>word;)
            tokens.push_back(std::move(word));
        
        return tokens;
    }
}