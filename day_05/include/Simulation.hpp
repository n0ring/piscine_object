#pragma once

#include "Report.hpp"
#include "Route.hpp"
#include <array>
#include <random>

class Simulation
{
public:
	Simulation(const Network &network, const IRouteStrategy &strategy, unsigned int seed);
	void attach(ITravelObserver &observer);
	void run(const std::vector<Train> &trains);

private:
	struct Journey
	{
		const Train &train;
		std::vector<Index> route;
		std::vector<double> distances;
		Index leg;
		Index node;
		Seconds ready;
		Seconds stationEventEnd;
		Seconds railDelay;
		Seconds movingAt;
		Seconds arriveAt;
		Seconds lastSample;
		std::string lastState;
		bool onRail;
		bool passing;
		bool finished;

		explicit Journey(const Train &train);
	};

	typedef std::array<Journey *, 2> Tracks;

	const Network &m_network;
	const IRouteStrategy &m_strategy;
	std::mt19937 m_random;
	std::vector<ITravelObserver *> m_observers;
	std::vector<bool> m_stations;
	std::vector<Tracks> m_tracks;

	void plan(std::vector<Journey> &journeys, const std::vector<Train> &trains);
	Seconds eventDelay();
	void arrive(Journey &journey, Seconds now);
	void dispatch(std::vector<Journey> &journeys, Seconds now);
	void enter(Journey &journey, Seconds now, bool oppositeWaiting);
	double position(const Journey &journey, Seconds now) const;
	void sample(Journey &journey, Seconds now, bool arrival = false);
	Seconds nextUpdate(const Journey &journey, Seconds now) const;
	void printAverages(const std::vector<Journey> &journeys) const;
};
