#include "Input.hpp"
#include "Simulation.hpp"
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>

static unsigned int getSeed()
{
	const char *value = std::getenv("TRAIN_SEED");
	if (!value)
		return std::random_device()();
	const std::string field(value);
	if (field.empty() || field.find_first_not_of("0123456789") != std::string::npos)
		throw std::runtime_error("TRAIN_SEED must be an unsigned integer");
	const unsigned long seed = std::stoul(field);
	if (seed > std::numeric_limits<unsigned int>::max())
		throw std::runtime_error("TRAIN_SEED is out of range");
	return static_cast<unsigned int>(seed);
}

int main(int argc, char **argv)
{
	if (argc == 2 && std::string(argv[1]) == "--help")
	{
		printHelp(argv[0]);
		return 0;
	}
	if (argc != 3)
	{
		printUsage(argv[0]);
		return 1;
	}
	try
	{
		const Network network = readNetwork(argv[1]);
		const std::vector<Train> trains = readTrains(argv[2], network);
		const FastestRoute route;
		ResultWriter writer(network);
		Simulation simulation(network, route, getSeed());
		simulation.attach(writer);
		simulation.run(trains);
	}
	catch (const std::exception &error)
	{
		std::cerr << "Error: " << error.what() << '\n';
		return 1;
	}
	return 0;
}
