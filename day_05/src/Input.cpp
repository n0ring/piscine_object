#include "Input.hpp"
#include <cmath>
#include <fstream>
#include <iostream>
#include <locale>
#include <set>
#include <sstream>
#include <stdexcept>

static std::vector<std::string> splitLine(const std::string &line)
{
	std::istringstream input(line);
	std::vector<std::string> fields;
	std::string field;

	while (input >> field)
	{
		if (field[0] == '#')
			break;
		fields.push_back(field);
	}
	return fields;
}

static std::vector<std::vector<std::string> > readRows(const std::string &path)
{
	std::ifstream input(path.c_str());
	std::vector<std::vector<std::string> > rows;
	std::string line;

	if (!input)
		throw std::runtime_error("cannot open " + path);
	while (std::getline(input, line))
		rows.push_back(splitLine(line));
	if (!input.eof() || input.bad())
		throw std::runtime_error("cannot read " + path);
	return rows;
}

static std::runtime_error lineError(const std::string &path, Index line,
	const std::string &message)
{
	return std::runtime_error(path + ":" + std::to_string(line + 1) + ": " + message);
}

static double number(const std::string &field, const char *name, bool allowZero = false)
{
	std::istringstream input(field);
	input.imbue(std::locale::classic());
	double value;

	if (!(input >> value) || input.peek() != std::char_traits<char>::eof()
		|| !std::isfinite(value) || value < 0.0 || (!allowZero && value == 0.0))
		throw std::runtime_error(std::string("invalid ") + name + ": " + field);
	return value;
}

static Seconds readTime(const std::string &field, bool departure)
{
	if (field.size() != 5 || field[2] != 'h'
		|| field[0] < '0' || field[0] > '9' || field[1] < '0' || field[1] > '9'
		|| field[3] < '0' || field[3] > '9' || field[4] < '0' || field[4] > '9')
		throw std::runtime_error("expected a time in HHhMM format: " + field);
	const int hours = (field[0] - '0') * 10 + field[1] - '0';
	const int minutes = (field[3] - '0') * 10 + field[4] - '0';
	if (minutes >= 60 || (departure && hours >= 24))
		throw std::runtime_error("time out of range: " + field);
	return hours * 3600 + minutes * 60;
}

Network readNetwork(const std::string &path)
{
	const auto rows = readRows(path);
	Network network;

	for (Index i = 0; i < rows.size(); ++i)
	{
		const auto &row = rows[i];
		if (row.empty())
			continue;
		try
		{
			if (row[0] == "Node" && row.size() == 2)
				network.addNode(row[1]);
			else if (row[0] != "Rail" || row.size() != 5)
				throw std::runtime_error("expected Node <name> or Rail <from> <to> <km> <km/h>");
		}
		catch (const std::runtime_error &error)
		{
			throw lineError(path, i, error.what());
		}
	}
	for (Index i = 0; i < rows.size(); ++i)
	{
		const auto &row = rows[i];
		if (row.empty() || row[0] != "Rail")
			continue;
		try
		{
			const double length = number(row[3], "rail length") * 1000.0;
			const double limit = number(row[4], "speed limit") / 3.6;
			if (!std::isfinite(length) || limit <= 0.0)
				throw std::runtime_error("rail dimensions out of range");
			network.addRail(row[1], row[2], length, limit);
		}
		catch (const std::runtime_error &error)
		{
			throw lineError(path, i, error.what());
		}
	}
	if (network.railCount() == 0)
		throw std::runtime_error(path + ": expected at least one rail");
	return network;
}

std::vector<Train> readTrains(const std::string &path, const Network &network)
{
	const auto rows = readRows(path);
	std::set<std::pair<std::string, Seconds> > trips;
	std::vector<Train> trains;

	for (Index i = 0; i < rows.size(); ++i)
	{
		const auto &row = rows[i];
		if (row.empty())
			continue;
		try
		{
			if (row.size() != 9)
				throw std::runtime_error("expected nine fields for a train (see --help)");
			if (row[0].find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")
				!= std::string::npos)
				throw std::runtime_error("train name must use letters, digits, '_' or '-'");
			const double mass = number(row[1], "mass");
			const double friction = number(row[2], "friction", true) * 9.81;
			const double acceleration = number(row[3], "traction") / mass - friction;
			const double braking = number(row[4], "brake force") / mass + friction;
			if (!std::isfinite(acceleration) || acceleration <= 0.0 || !std::isfinite(braking)
				|| braking <= 0.0)
				throw std::runtime_error("train needs positive net acceleration and braking");
			const Index from = network.findNode(row[5]);
			const Index to = network.findNode(row[6]);
			if (from == to)
				throw std::runtime_error("departure and arrival stations must differ");
			const Seconds departure = readTime(row[7], true);
			const Seconds stop = readTime(row[8], false);
			std::string filenameName = row[0];
			for (char &ch : filenameName)
			{
				if (ch >= 'A' && ch <= 'Z')
					ch = static_cast<char>(ch - 'A' + 'a');
			}
			if (!trips.emplace(filenameName, departure).second)
				throw std::runtime_error("duplicate result filename for " + row[0]);
			trains.push_back(Train{trains.size(), row[0], acceleration, braking,
				from, to, departure, stop});
		}
		catch (const std::runtime_error &error)
		{
			throw lineError(path, i, error.what());
		}
	}
	if (trains.empty())
		throw std::runtime_error(path + ": expected at least one train");
	return trains;
}

void printUsage(const char *program)
{
	std::cerr << "Usage: " << program << " <network-file> <trains-file>\n"
		<< "       " << program << " --help\n";
}

void printHelp(const char *program)
{
	std::cout << "Usage: " << program << " <network-file> <trains-file>\n\n"
		<< "Network file (distances in km, speed limits in km/h):\n"
		<< "  Node CityA\n  Node CityB\n  Rail CityA CityB 15.0 250.0\n\n"
		<< "Train file (one train per line):\n"
		<< "  <name> <tonnes> <friction> <traction-kN> <brake-kN> "
		<< "<from> <to> <departure-HHhMM> <stop-HHhMM>\n"
		<< "  TrainAB 80 0.05 356.0 30.0 CityA CityB 14h10 00h10\n\n"
		<< "Rails are bidirectional. Intermediate RailNode* nodes are junctions.\n"
		<< "Blank lines and # comments are allowed.\n";
}
