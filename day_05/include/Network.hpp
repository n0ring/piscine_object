#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <vector>

typedef std::size_t Index;

struct Rail
{
	Index first;
	Index second;
	double length;
	double speedLimit;

	Index other(Index node) const;
};

class Network
{
public:
	void addNode(const std::string &name);
	void addRail(const std::string &first, const std::string &second,
		double length, double speedLimit);
	Index findNode(const std::string &name) const;
	const std::string &getName(Index node) const;
	const Rail &getRail(Index rail) const;
	const std::vector<Index> &getRails(Index node) const;
	Index nodeCount() const;
	Index railCount() const;

private:
	std::map<std::string, Index> m_nodeIndices;
	std::vector<std::string> m_names;
	std::vector<std::vector<Index> > m_connections;
	std::vector<Rail> m_rails;
};
