#include "Report.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>
#include <stdexcept>

std::string formatTime(Seconds elapsed, const char *suffix)
{
	std::ostringstream time;
	time << std::setfill('0') << std::setw(2) << elapsed / 3600 << 'h'
		<< std::setw(2) << (elapsed / 60) % 60 << suffix;
	return time.str();
}

ResultWriter::ResultWriter(const Network &network) : m_network(network)
{
}

void ResultWriter::update(const Train &train, const TravelSample &sample)
{
	m_samples[train.id].push_back(sample);
}

static double cell(double position, double count)
{
	return std::min(count - 1.0, std::floor(position / 1000.0));
}

static void writeSample(std::ostream &file, const Network &network, const TravelSample &sample)
{
	file << '[' << formatTime(sample.elapsed) << "] - [" << network.getName(sample.from)
		<< "][" << network.getName(sample.to) << "] - [" << std::fixed
		<< std::setprecision(2) << sample.remaining / 1000.0 << "km] - ["
		<< sample.state << "] - ";
	const double count = std::ceil(sample.railLength / 1000.0);
	if (count >= 9007199254740992.0)
		throw std::runtime_error("rail is too long to print a cell per kilometre");
	const double trainCell = cell(sample.position, count);
	const double blockedCell = sample.blocker < 0.0 ? -1.0 : cell(sample.blocker, count);
	for (double i = 0.0; i < count; ++i)
		file << '[' << (i == blockedCell ? 'O' : i == trainCell ? 'x' : ' ') << ']';
	file << '\n';
}

void ResultWriter::finish(const Train &train, Seconds elapsed)
{
	const std::string path = train.name + "_" + formatTime(train.departure) + ".result";
	std::ofstream file(path.c_str());
	if (!file)
		throw std::runtime_error("cannot write " + path);
	file.imbue(std::locale::classic());
	file << "Train : " << train.name << "\nFinal travel time : " << formatTime(elapsed, "m") << '\n';
	for (const auto &sample : m_samples.at(train.id))
		writeSample(file, m_network, sample);
	file.close();
	if (!file)
		throw std::runtime_error("cannot finish writing " + path);
	m_samples.erase(train.id);
}
