#pragma once

#include "Train.hpp"

Network readNetwork(const std::string &path);
std::vector<Train> readTrains(const std::string &path, const Network &network);
void printUsage(const char *program);
void printHelp(const char *program);
