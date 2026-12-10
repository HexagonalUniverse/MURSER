/** @file       <MURSER/hsched.cpp>
 *  @brief		The library's lifecycle, starting and stopping the logging.
 *  @date       August 2026.
 *  @author     @HexagonalUniverse
 **/

#include <hsched.h>
#include <hlog.h>

#include "murser.hpp"


/*
 *
 *  Lifecycle
 *
 */

HSCHED_API int
hsched_init(void)
{
    const int init_rc = hlog_init("hsched");
    if (init_rc != 0) {
        return - 1;
    }


    return 0;
}


HSCHED_API int
hsched_exit(void)
{
    hlog_exit();
    return 0;
}






#if 0
#include <PTAPI/PT.hpp>
#include <PTAPI/ExecTime.hpp>


// Nó vei... Que trem horrível...
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wfloat-conversion"
#pragma GCC diagnostic ignored "-Wold-style-cast"

struct solSSP: public PTAPI::Solution {
    std::vector<int> sol;
};

class SSP : public PTAPI::Problem<solSSP>
{
private:

    int numberJobs;
    int numberTools;
    int capacityMagazine;
    int sum = 0;
    std::string fn;
    std::vector<std::vector<bool>>  toolJob;
    std::vector<std::vector<int>>  JobTools;


public:
    SSP(std::string filename) {

        fn = filename;
        std::string line;
        std::ifstream ifs;
        int i = 0;
        int j = 0;
        ifs.open(filename);

        if ( ifs.is_open() ) {

            getline(ifs,line);
            numberJobs = std::stoi(line);

            getline(ifs,line);
            numberTools = std::stoi(line);

            getline(ifs,line);
            capacityMagazine = std::stoi(line);
            toolJob.assign(numberTools, std::vector<bool>(numberJobs,false));
            JobTools.resize(numberJobs);

            while(getline(ifs,line)){

                std::stringstream ss(line);
                while ( getline(ss ,line, ' ')){
                    toolJob[i][j] = std::stoi(line);
                    if(toolJob[i][j]){
                        JobTools[j].push_back(i);
                        ++sum;
                    }
                    j++;
                }
                j=0;
                i++;
            }
            ifs.close();

        }else{
            std::cout << "Could not open file! \n";
        }
    }

    virtual ~SSP(void)
    {

    }

    solSSP construction(void)
    {
        solSSP ss;
        std::random_device rnd_device;
        std::mt19937 mersenne_engine {rnd_device()};

        for(int i=0; i< numberJobs; i++){
            ss.sol.push_back(i);
        }

        std::shuffle(begin(ss.sol), end(ss.sol), mersenne_engine);

        ss.evalSol = evaluate(ss);
        ss.Nup = false;
        ss.Ndown = false;

        return ss;
    }

    // 2-opt neighbor movement
    solSSP neighbor(solSSP sol)
    {
        solSSP s;
        s.sol = sol.sol;
        int first = 0;
        int last = 0;
        std::random_device rnd_device;
        std::mt19937 mersenne_engine {rnd_device()};
        std::uniform_int_distribution<int> dist {0, (numberJobs-1)};

        do {
            first = dist(mersenne_engine);
            last = dist(mersenne_engine);
        } while(first == last);

        if (first > last)std::swap(first,last);

        while (first < last) {
            std::swap(s.sol[first], s.sol[last]);
            first++;
            last--;
        }

        s.Nup = sol.Nup;
        s.Ndown = sol.Ndown;


        return s;
    }

    double evaluate(solSSP sol)
    {

        int pipes_count = 0;
        int last_full = 0;
        std::vector<int> last_seen(numberTools);
        std::vector<std::vector<int>> M;


        //Completa o last_seen
        for(int i = 0; i < numberTools; ++i){
            if(toolJob[i][sol.sol[0]]) last_seen[i] = 0;
            else last_seen[i] = -1;
        }
        M.push_back(JobTools[sol.sol[0]]);


        for(int e = 1; e < numberJobs; ++e){

            M.push_back(JobTools[sol.sol[e]]);

            for (auto t = JobTools[sol.sol[e]].begin(); t != JobTools[sol.sol[e]].end(); ++t){

                if(last_full <= last_seen[*t]){

                    ++pipes_count;

                    for(int i = (last_seen[*t]+1); i < e; ++i){

                        M[i].push_back(*t);
                        if((int)M[i].size() == capacityMagazine) last_full = i;
                    }
                }
                last_seen[*t] = e;
            }

            if((int)M[e].size() == capacityMagazine) last_full = e;

        }

        float result = (sum - capacityMagazine - pipes_count);
        if  (result < 0.0) result = 0.0;

        return result;
    }
};

#pragma GCC diagnostic pop

#endif


