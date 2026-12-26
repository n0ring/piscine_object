#include "Network.hpp"
#include <stdexcept>

Index Rail::other(Index node) const
{
	return node == first ? second : first;
}

void Network::addNode(const std::string &name)
{
	if (!m_nodeIndices.emplace(name, m_names.size()).second)
		throw std::runtime_error("duplicate node " + name);
	m_names.push_back(name);
	m_connections.push_back(std::vector<Index>());
}

void Network::addRail(const std::string &first, const std::string &second,
	double length, double speedLimit)
{
	Index from = findNode(first);
	Index to = findNode(second);
	if (from == to)
		throw std::runtime_error("a rail must connect two different nodes");
	m_connections[from].push_back(m_rails.size());
	m_connections[to].push_back(m_rails.size());
	m_rails.push_back(Rail{from, to, length, speedLimit});
}

Index Network::findNode(const std::string &name) const
{
	auto node = m_nodeIndices.find(name);
	if (node == m_nodeIndices.end())
		throw std::runtime_error("unknown node " + name);
	return node->second;
}

const std::string &Network::getName(Index node) const
{
	return m_names[node];
}

const Rail &Network::getRail(Index rail) const
{
	return m_rails[rail];
}

const std::vector<Index> &Network::getRails(Index node) const
{
	return m_connections[node];
}

Index Network::nodeCount() const
{
	return m_names.size();
}

Index Network::railCount() const
{
	return m_rails.size();
}
