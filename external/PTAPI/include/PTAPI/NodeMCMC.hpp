/**
 *  @file       <PTAPI/NodeMCMC.hpp>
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
 *      - Minor documentation;
 *      - Replica-aware `construction`/`neighbor` (`replica_id` parameter);
 *      - Acceptance draws via `Problem::uniform(replica_id)`.
 *
 *  @date   August 2026.
 *  @author @HexagonalUniverse
 */

#pragma once

#include <random>
#include <atomic>

#include "Consumer.hpp"


namespace PTAPI {

/**
 *
 * @tparam S
 */
template<typename S>
class NodeMCMC: public Node {
private:
	int MCL;
	atomic_int nUp = 0;
	atomic_int nDown = 0;
	int currentMCMC = 0;
	int evalValue = 0;
	double temp;
	PTAPI::Problem<S> * prob; // misleading: "prob" as problem? in a "probability" context? wow.
	S sol;
	S neigh;
	S neighAux;
	int accept = 0;
	S bestSol;
	Consumer<S>* pool;
	bool firstTemp = false;
	bool lastTemp = false;
	atomic_bool fase = true;
	atomic_bool final = false;
	atomic_bool stop = false;
	atomic_bool th2 = false;
	std::function<void(void)> exec;
	std::mutex mtxPara;

	/** This replica's index: creation order in @ref PT::start, i.e. temperature order. */
	const uint32_t replica_id;


public:

	NodeMCMC(int MCL_, std::atomic<int>* PTL_, double temp_, PTAPI::Problem<S>* prob_,Consumer<S>* pool_, int timePTEnd, float maxPerc, uint32_t replica_id_);
	~NodeMCMC();
	void run();
	bool ready();
	bool notify();
	bool observer(Node* from);
	double getTemp();
	int getEnergia();
	double getAccept();
	void start();
	void setSolUp();
	double getFlow();
	void resetFlow();
	void threadRun();
	S getSol();
	void updateFlow();
	void setLastTemp();
	void setFirstTemp();
	void trySetLabels();
	void setTemp(double t);
	void setSol(const S & sol_);
	bool setBestSol(const S & sol_);

    inline uint32_t get_replica_id(void) const noexcept { return replica_id; }

    inline double uniform(void) noexcept
    {   // +1 callback pra facilitar, dadas as abstrações...
        // embora seja virtuoso conferir a validade de `prob`, br assumir que tá tranquilo, já que o resto também assim o faz...
        return prob->uniform(replica_id);
    }

};


template<typename S>
NodeMCMC<S>::NodeMCMC(int MCL_, std::atomic<int>* PTL_, double temp_, PTAPI::Problem<S>* prob_,Consumer<S>* pool_, int timePTEnd, float maxPerc, uint32_t replica_id_)
:MCL(MCL_)
,temp(temp_)
,prob(prob_)
,pool(pool_)
,replica_id(replica_id_)
{
	execMax = PTL_;
	maxtime = timePTEnd;
	maxPercPTL = maxPerc;
	indexPT = &pool_->getIndexPT();
	prob->inform_temperature(replica_id, temp);
	sol = prob->construction(replica_id);
	if (sol.is_valid()) {
		bestSol = sol;
	}
				
}

template<typename S>
NodeMCMC<S>::~NodeMCMC(){
}

template<typename S>
void NodeMCMC<S>::run()
{
	// `temp` only changes between runs (@ref setTemp, from the swap node), so once per batch suffices.
	prob->inform_temperature(replica_id, temp);

    //  Markov Chain Monte Carlo loop.
	for (uint32_t mc_index = 0u, mcl = (uint32_t) MCL; mc_index < mcl; ++ mc_index) {

		// create neighbor									
		neigh = prob->neighbor(sol, replica_id);

		// Calc evaluate function
	    // obs.: se é o "problema" que vai avaliar a solução, pra começo de conversa, esse estado deveria ser guardado fora
	    // da estrutura da solução...
		neigh.evalSol = prob->evaluate(neigh); 

		// Save best sol
	    // obs.: o control de fluxo tá dentro do método, o que é confuso com o nome dele...
		setBestSol(neigh);
				
		//calc delta
	    // obs.: se esse é o tipo de comentário que se insiste em fazer, é só melhor NÃO.
		double delta = neigh.evalSol - sol.evalSol;

	    // obs.: std::exp( - std::max( 0.0, delta ) / temp ) resolve já, tlgd né? daí não tem que duplicar a lógica de
	    // aceitação e os krl... dxar assim por enquanto fds, mas plmds

		// Less or equal to 0, accepted
		if (delta <= 0.0) {
			// 
			sol = neigh;
			++ accept;

		} else {
			//Calc of probability of acceptance
		    // Random experiment:
		    // p: boltzmann distribution, e^{ - \\Delta E / T }, x ~ [0, 1[
			const double p = std::exp(- delta / temp );
            const double x = uniform();

			//Swap accept
			if (x <= p) {
				sol = neigh;
				++ accept;

			} else {

			    // obs.: novo callback pro "problema" pra saber que a solução foi rejeitada.
			    // ajuda a juntar estatísticas...
				prob->inform_rejected(replica_id, neigh);
			}

		}
	}


    // wtf "theEnd()"?
	if (theEnd()) {
		pool->theEnd(bestSol);
		endN = true;
	}
	
	// Reset to receve new request
	reset();
	// Notify nodes forward	
	notify();
}

// Checks dependencies against connected nodes
template<typename S>
bool NodeMCMC<S>::ready(){
	
	for(std::vector<std::pair<Node*,bool>>::iterator it = edgeto.begin(); it != edgeto.end(); it++){
		if(!it->second) return false;
	}
	
	return true;
}

// Notifies all forward nodes connected to the MC node
template<typename S>
bool NodeMCMC<S>::notify(){
	
	for(std::vector<std::pair<Node*,bool>>::iterator it = edgeFrom.begin(); it != edgeFrom.end(); it++){
		Node* to = it->first;
		if(!to->observer(this))return false; 	
	}
	
	return true;
}

// Received notifications from connected nodes
template<typename S>
bool NodeMCMC<S>::observer(Node* from){
	bool status = false;
	bool ready = true;
	
	mtxNode.lock();
	for(std::vector<std::pair<Node*,bool>>::iterator it = edgeto.begin(); it != edgeto.end(); it++){
		
		if(it->first == from){
			it->second = true;
			status = true;
		}
		
		if(!it->second) ready = false;
	}
	mtxNode.unlock();
	
	// Check dependency, if not, place it in the execution queue
	if((ready) && (!finish() || !endN)){
		pool->execAsync(this);	
	}
	
	return status;
}

// Returns the temperature
template<typename S>
double NodeMCMC<S>::getTemp(){
	return temp;
}

// Return the energy
template<typename S>
int NodeMCMC<S>::getEnergia(){
	return sol.evalSol;
}

// Return current solution
template<typename S>
S NodeMCMC<S>::getSol(void) {
	return sol;
}

// Change current solution
template<typename S>
void NodeMCMC<S>::setSol(const S & sol_) {
	sol = sol_;
	setBestSol(sol);
}

// keep the best solution
template<typename S>
bool NodeMCMC<S>::setBestSol(const S & sol_) {
	if (sol_.is_valid() && (sol_.evalSol < bestSol.evalSol)) {
		bestSol = sol_;
		pool->setBestSol(sol_,execAtual);
		return true;
	}
	
	return false;
}

// Places the node in the execution queue
template<typename S>
void NodeMCMC<S>::start(){
	pool->execAsync(this);
}

// Seta uma nova Temperatura
template<typename S>
void NodeMCMC<S>::setTemp(double t){
	temp = t;
}

// Returns the acceptance rate
template<typename S>
double NodeMCMC<S>::getAccept(){
	double rate = ((double)accept/(double)(execAtual*MCL));
	accept = 0;
	return rate;
}

// Check if it is the last temperature
template<typename S>
void NodeMCMC<S>::setLastTemp(){
	lastTemp = true;
}

// Check if it is the first temperature
template<typename S>
void NodeMCMC<S>::setFirstTemp(){
	firstTemp = true;
}

// Load roundtrip labels
template<typename S>
void NodeMCMC<S>::trySetLabels(){
	if(firstTemp){
		sol.Nup = true;
		sol.Ndown = false;
	} else if(lastTemp){
		sol.Nup = false;
		sol.Ndown = true;
	}
}

// Update the flow 
template<typename S>
void NodeMCMC<S>::updateFlow(){
	if(sol.Nup) ++nUp;
	else if(sol.Ndown) ++nDown;
}

// Return the flow
template<typename S>
double NodeMCMC<S>::getFlow(){	
	
	if((nUp+nDown) == 0) return 0;
	double f = ((double)nUp/(double)(nUp+nDown));
	return f; 
}

// Reset the flow
template<typename S>
void NodeMCMC<S>::resetFlow(){	
		
	nUp = 0;
	nDown = 0;
}


}

