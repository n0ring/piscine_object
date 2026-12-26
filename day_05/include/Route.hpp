#pragma once

#include "Train.hpp"

class IRouteStrategy
{
public:
	virtual ~IRouteStrategy() {}
	virtual std::vector<Index> findRoute(const Network &network, const Train &train,
		const std::vector<bool> &stations) const = 0;
};

class FastestRoute : public IRouteStrategy
{
public:
	std::vector<Index> findRoute(const Network &network, const Train &train,
		const std::vector<bool> &stations) const override;
};
