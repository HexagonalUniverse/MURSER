/**
 *  @file       <PTAPI/Node.hpp>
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

#include <vector>
#include <memory>
#include <cmath> 
#include <mutex>
#include <atomic>
#include <algorithm>
#include <iostream>
#include "Problem.hpp"


namespace PTAPI {
class Node {
    //private:

protected:
    std::atomic<int>* execMax;
    std::mutex mtxNode;
    int execAtual = 0;
    int maxtime = 0; // [ms]
    float maxPercPTL = 0.0;
    bool endN = false;
    std::atomic<int>* indexPT;
    std::vector<std::pair<Node*,bool>> edgeFrom;
    std::vector<std::pair<Node*,bool>> edgeto;
    // steady: wsl's wall clock jumps.
    //std::chrono::high_resolution_clock::time_point start;
    std::chrono::steady_clock::time_point start;
public:
    Node();
    ~Node();
    virtual void run() = 0;
    virtual bool ready() = 0;
    virtual bool notify() = 0;
    virtual bool observer(Node* from) = 0;
    bool addEdge(Node* from, Node* to);
    bool theEnd();
    bool finish();
    void reset();
    void printEdgeto();
    void printEdgeFrom();
};

Node::Node(){
    //start = std::chrono::high_resolution_clock::now();
    start = std::chrono::steady_clock::now();
}

Node::~Node(){
}

bool Node::addEdge(Node* from, Node* to){
    if (from == this){
        edgeFrom.push_back(std::make_pair(to,true));
        return true;
    } else if(to == this){
        edgeto.push_back(std::make_pair(from,false));
        return true;
    }else{
        std::cout<<"This edge isn't related with this node!!!!"<<std::endl;
        return false;
    }
}

void Node::reset(){
    for(std::vector<std::pair<Node*,bool>>::iterator it = edgeto.begin(); it != edgeto.end(); it++){
        it->second = false;
    }
}

bool Node::theEnd(){
    execAtual++;
    //auto duration = std::chrono::high_resolution_clock::now() - start;
    auto duration = std::chrono::steady_clock::now() - start;
    if((maxtime > 0) && (std::chrono::duration_cast<std::chrono::milliseconds>(duration).count() >= maxtime)){
        return true;
    }

    if((maxPercPTL > 0.0) && ((*indexPT+(*execMax * maxPercPTL)) < execAtual)){
        //	std::cout <<"current PTL:" << execAtual<<"\n";
        return true;
    }

    return (*execMax <= execAtual);
}

bool Node::finish(){
    return (*execMax <= execAtual);
}

void Node::printEdgeto(){
    std::cout<<"Node:"<<this<<std::endl;

    for(std::vector<std::pair<Node*,bool>>::iterator it = edgeto.begin(); it != edgeto.end(); it++){
        std::cout<<"Pointer:"<<it->first<<" status:"<<it->second<<std::endl;
    }
}

void Node::printEdgeFrom(){
    std::cout<<"Node:"<<this<<std::endl;

    for(std::vector<std::pair<Node*,bool>>::iterator it = edgeFrom.begin(); it != edgeFrom.end(); it++){
        std::cout<<"Pointer:"<<it->first<<" status:"<<it->second<<std::endl;
    }
}

}
