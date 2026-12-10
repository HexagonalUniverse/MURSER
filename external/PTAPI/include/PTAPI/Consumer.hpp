/**
 *  @file       <PTAPI/Consumer.hpp>
 *  @brief      ...
 *  @details    ...
 *
 *  @copyright
 *  Copyright (c) @JavaCaeLa
 *
 *  This file is licensed under the Creative Commons
 *  Attribution-NonCommercial (CC BY-NC) license.
 *
 *  @author @JavaCaeLa
 *  @see    https://github.com/JavaCaeLa
 *
 *
 *  -------------------------
 *  @section    Modifications
 *
 *  This src. file has been modified from the original version, at https://github.com/ALBA-CODES/PTAPI.
 *  Changes include:
 *      - Addition of namespaces;
 *      - Minor re-structuring;
 *      - Minor documentation.
 *
 *  @date   August 2026.
 *  @author @HexagonalUniverse
 */

#pragma once

#include <memory>
#include <thread>  
#include <vector> 
#include <tuple>      
#include <iostream>
#include <sstream>
#include "Pool.hpp"
#include <hlog.h>	// @hack: names PT threads for hlog.

namespace PTAPI {

template<typename S>
class Consumer {
	private:
		unsigned threadCount;
		std::vector<std::thread> threads;
		std::vector<Pool> buff;
		std::atomic<unsigned> index{0};
		std::atomic<int> bestV{INT_MAX};
		std::atomic<int> indexPT{0};
		std::atomic<int> maxDif{0};
		bool finish{true};
		std::mutex mtxSol;
		atomic_int end{0};
		int maxEnd{0};
		S bestSol;
	public:		
		Consumer(unsigned nTh);
		void execAsync(Node* item);
		void run(unsigned i);
		void finished();
		bool theEnd();
		bool theEnd(S sol_);
		void setMaxEnd(int maxEnd_);
		void setBestSol(const S & b, unsigned i);
		void setMaxEnd();
		S getBestSol();
		int getEnd();
		std::atomic<int> & getIndexPT(void) noexcept;
		std::atomic<int>* getMaxDif();
		int getStopC();
};



template<typename S>
Consumer<S>::Consumer(unsigned nTh){
	
	threadCount = nTh;
	
	for (unsigned n = 0; n != threadCount; ++n) {
		buff.emplace_back();
	}
	
	for (unsigned n = 0; n != threadCount; ++n) {
		threads.emplace_back([&, n]{ run(n); });
	}
}

template<typename S>
void Consumer<S>::run(unsigned i){

	{	// @hack: thread name for hlog.
		wchar_t name[16];
		swprintf(name, 16, L"PT-%u", i);
		hlog_set_thread_name_w(name);
	}

	Node* c;
	while(finish){
		for(unsigned n = 0; n != threadCount; ++n){
			if((c = buff[(i + n) % threadCount].pop())){
				c->run();
				break;
			}
		}
	}

}

template<typename S>
void Consumer<S>::finished(){
// End the thread	
	while(!(maxEnd <= end)) finish = true;	
	finish = false;
	for(auto& t:threads) t.join();
}

template<typename S>
bool Consumer<S>::theEnd(){
	end++;
	return (maxEnd <= end);	
}

template<typename S>
bool Consumer<S>::theEnd(S sol_){
 
	{
		std::unique_lock<std::mutex> lock{mtxSol};
		end++;
		if (sol_.evalSol < bestSol.evalSol) bestSol=sol_;
	}
return (maxEnd <= end);	
}

template<typename S>
void Consumer<S>::setBestSol(const S & b, unsigned i) {
	if(b.evalSol < bestV){
		bestV = b.evalSol;
		indexPT = i;
	}
}

template<typename S>
void Consumer<S>::setMaxEnd(int maxEnd_){
	maxEnd = maxEnd_;	
}

template<typename S>
void Consumer<S>::setMaxEnd(){
	++maxEnd;	
}

template<typename S>
S Consumer<S>::getBestSol(){
 return bestSol;	
}

template<typename S>
int Consumer<S>::getEnd(){
 return end;	
}

template<typename S>
std::atomic<int> & Consumer<S>::getIndexPT(void) noexcept {
    return indexPT;
}

template<typename S>
std::atomic<int>* Consumer<S>::getMaxDif(){
 return &maxDif;
}

template<typename S>
void Consumer<S>::execAsync(Node* item){
	auto i = index++;
	buff[i % threadCount].push(item);
}

}
