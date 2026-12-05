#include "toysh/parser.hpp"

#include <utility>
#include <sstream>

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

    

    void parse_tokens(
        const std::vector<std::string>& tokens,
        std::vector<Command>& cmds,
        bool& is_background,
        const char*& syntax_error
    ){
        toysh::Command cur_cmd;

        const auto is_op=[](const std::string& token) {
            return token=="<"||token==">"||token ==">>"||
                    token =="|"|| token=="&";
        };

        for(std::size_t i=0;i<tokens.size();i++){
            const auto & token=tokens[i];

            if(!is_op(token)){
                cur_cmd.cmd_args.push_back(token);  
                continue;
            }

            if (token=="&") {
                //&只能出现在整条命令最后
                if(i!=tokens.size()-1){
                    syntax_error="'&' must appear at the end";
                    break;
                }

                is_background=true;
                continue;
            }
            if(token=="|"){

                if(cur_cmd.cmd_args.empty()){
                    syntax_error="expected a command before '|'";
                    break;
                }
                //这里我只实现重定向两端的功能
                if(!cmds.empty()&&cur_cmd.infile.has_value()){
                    syntax_error="input redirection only allowed on first command";
                    break;
                }

                if(cur_cmd.outfile.has_value()){
                    syntax_error="output redirection only allowed on last command";
                    break;
                }

                cmds.push_back(std::move(cur_cmd));
                cur_cmd=toysh::Command{};
                continue;
            }
            if(i+1==tokens.size()|| is_op(tokens[i+1])){
                syntax_error="expected a filename after redirection operator";
                break;
            }

            const bool is_in=token=="<";
            auto& file=is_in?cur_cmd.infile:cur_cmd.outfile;

            //防止重复重定向
            if(file.has_value()){
                syntax_error=is_in?"duplicate input redirection":"duplicate output redirection";
                break;
            }

            file=tokens[++i];

            //判断是否追加
            if(!is_in)
                cur_cmd.is_append=(token==">>");
        }

        if (syntax_error == nullptr) {
            if (cur_cmd.cmd_args.empty()){
                 syntax_error="missing command";
            }else{
                cmds.push_back(std::move(cur_cmd));
            }
        }
    }
} 
