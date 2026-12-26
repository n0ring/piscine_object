#include "Route.hpp"
#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <queue>
#include <stdexcept>
#include <utility>

std::vector<Index> FastestRoute::findRoute(const Network &network, const Train &train,
	const std::vector<bool> &stations) const
{
	typedef std::pair<double, Index> Candidate;
	std::priority_queue<Candidate, std::vector<Candidate>, std::greater<Candidate> > queue;
	std::vector<double> times(network.nodeCount(), std::numeric_limits<double>::infinity());
	std::vector<Index> previous(network.nodeCount(), network.railCount());

	times[train.from] = 0.0;
	queue.push(Candidate(0.0, train.from));
	while (!queue.empty())
	{
		const Candidate current = queue.top();
		queue.pop();
		const Index node = current.second;
		if (current.first > times[node])
			continue;
		if (node == train.to)
			break;
		for (Index railIndex : network.getRails(node))
		{
			const Rail &rail = network.getRail(railIndex);
			const Index next = rail.other(node);
			const double time = current.first + std::ceil(Motion(train, rail).duration())
				+ (stations[next] && next != train.to ? train.stop : 0);
			if (time < times[next])
			{
				times[next] = time;
				previous[next] = railIndex;
				queue.push(Candidate(time, next));
			}
		}
	}
	if (previous[train.to] == network.railCount())
		throw std::runtime_error("no route for " + train.name + " from "
			+ network.getName(train.from) + " to " + network.getName(train.to));
	std::vector<Index> route;
	for (Index node = train.to; node != train.from;)
	{
		const Index railIndex = previous[node];
		route.push_back(railIndex);
		node = network.getRail(railIndex).other(node);
	}
	std::reverse(route.begin(), route.end());
	return route;
}
