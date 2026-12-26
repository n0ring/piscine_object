#include "Simulation.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

static const Seconds k_noUpdate = std::numeric_limits<Seconds>::max();
static const Seconds k_sampleInterval = 60;

static Seconds motionSeconds(double seconds)
{
	if (seconds >= 9007199254740992.0)
		throw std::runtime_error("travel duration out of range");
	return static_cast<Seconds>(std::ceil(seconds));
}

Simulation::Journey::Journey(const Train &train)
	: train(train), leg(0), node(train.from), ready(train.departure),
	  stationEventEnd(train.departure), railDelay(-1), movingAt(0), arriveAt(0),
	  lastSample(-1), onRail(false), passing(false), finished(false)
{
}

Simulation::Simulation(const Network &network, const IRouteStrategy &strategy, unsigned int seed)
	: m_network(network), m_strategy(strategy), m_random(seed)
{
}

void Simulation::attach(ITravelObserver &observer)
{
	m_observers.push_back(&observer);
}

Seconds Simulation::eventDelay()
{
	// One draw per station visit and per leg. A delay occupies its node or track.
	if (std::uniform_int_distribution<int>(1, 10)(m_random) != 1)
		return 0;
	return std::uniform_int_distribution<int>(30, 180)(m_random);
}

void Simulation::plan(std::vector<Journey> &journeys, const std::vector<Train> &trains)
{
	m_tracks.assign(m_network.railCount(), Tracks{{nullptr, nullptr}});
	m_stations.assign(m_network.nodeCount(), false);
	for (Index node = 0; node < m_network.nodeCount(); ++node)
		m_stations[node] = m_network.getName(node).compare(0, 8, "RailNode") != 0;
	for (const Train &train : trains)
	{
		m_stations[train.from] = true;
		m_stations[train.to] = true;
	}
	journeys.reserve(trains.size());
	for (const Train &train : trains)
	{
		journeys.emplace_back(train);
		Journey &journey = journeys.back();
		journey.route = m_strategy.findRoute(m_network, train, m_stations);
		journey.distances.assign(journey.route.size() + 1, 0.0);
		for (Index leg = journey.route.size(); leg > 0; --leg)
		{
			const Rail &rail = m_network.getRail(journey.route[leg - 1]);
			motionSeconds(Motion(train, rail).duration());
			journey.distances[leg - 1] = journey.distances[leg] + rail.length;
		}
		journey.ready += eventDelay();
		journey.stationEventEnd = journey.ready;
	}
}

void Simulation::arrive(Journey &journey, Seconds now)
{
	const Index railIndex = journey.route[journey.leg];
	const Rail &rail = m_network.getRail(railIndex);
	sample(journey, now, true);
	for (Journey *&occupant : m_tracks[railIndex])
	{
		if (occupant == &journey)
			occupant = nullptr;
	}
	journey.onRail = false;
	journey.node = rail.other(journey.node);
	++journey.leg;
	if (journey.leg == journey.route.size())
	{
		journey.finished = true;
		for (ITravelObserver *observer : m_observers)
			observer->finish(journey.train, now - journey.train.departure);
		return;
	}
	journey.railDelay = -1;
	journey.stationEventEnd = now;
	journey.ready = now;
	if (m_stations[journey.node])
	{
		journey.stationEventEnd += eventDelay();
		journey.ready = journey.stationEventEnd + journey.train.stop;
	}
}

void Simulation::enter(Journey &journey, Seconds now, bool oppositeWaiting)
{
	const Index railIndex = journey.route[journey.leg];
	Tracks &tracks = m_tracks[railIndex];
	Journey *other = tracks[0] ? tracks[0] : tracks[1];
	if ((tracks[0] && tracks[1]) || (other && (other->node != journey.node || oppositeWaiting)))
		return;

	if (journey.railDelay < 0)
		journey.railDelay = eventDelay();
	const Rail &rail = m_network.getRail(railIndex);
	const Seconds movingAt = now + journey.railDelay;
	const Seconds arriveAt = movingAt + motionSeconds(Motion(journey.train, rail).duration());
	// The second track is reserved for a train that will reach the exit first.
	if (other && arriveAt >= other->arriveAt)
		return;

	tracks[tracks[0] ? 1 : 0] = &journey;
	journey.onRail = true;
	journey.passing = other != nullptr;
	journey.movingAt = movingAt;
	journey.arriveAt = arriveAt;
}

void Simulation::dispatch(std::vector<Journey> &journeys, Seconds now)
{
	std::vector<Journey *> waiting;
	std::vector<std::array<bool, 2> > waitingDirections(m_network.railCount(),
		std::array<bool, 2>{{false, false}});
	for (Journey &journey : journeys)
	{
		if (!journey.finished && !journey.onRail && journey.ready <= now)
			waiting.push_back(&journey);
	}
	std::sort(waiting.begin(), waiting.end(), [](const Journey *left, const Journey *right)
	{
		if (left->ready != right->ready)
			return left->ready < right->ready;
		return left->train.id < right->train.id;
	});
	for (const Journey *journey : waiting)
	{
		const Index index = journey->route[journey->leg];
		const Index direction = journey->node == m_network.getRail(index).first ? 0 : 1;
		waitingDirections[index][direction] = true;
	}
	for (Journey *journey : waiting)
	{
		const Index index = journey->route[journey->leg];
		const Index direction = journey->node == m_network.getRail(index).first ? 0 : 1;
		enter(*journey, now, waitingDirections[index][1 - direction]);
	}
}

double Simulation::position(const Journey &journey, Seconds now) const
{
	const Rail &rail = m_network.getRail(journey.route[journey.leg]);
	return Motion(journey.train, rail).position(static_cast<double>(now - journey.movingAt));
}

void Simulation::sample(Journey &journey, Seconds now, bool arrival)
{
	const Index railIndex = journey.route[journey.leg];
	const Rail &rail = m_network.getRail(railIndex);
	double travelled = 0.0;
	double blocker = -1.0;
	std::string state;
	if (arrival)
	{
		travelled = rail.length;
		state = "Stopped";
	}
	else if (journey.onRail)
	{
		const Motion motion(journey.train, rail);
		const double elapsed = static_cast<double>(now - journey.movingAt);
		travelled = motion.position(elapsed);
		state = motion.state(elapsed);
		if (journey.passing)
			state = "Overtake / " + state;
	}
	else if (now < journey.stationEventEnd)
		state = "Station event";
	else if (now < journey.ready)
		state = "Stopped at station";
	else
	{
		state = "Waiting for rail";
		for (const Journey *occupant : m_tracks[railIndex])
		{
			if (!occupant)
				continue;
			const double offset = position(*occupant, now);
			const double relative = occupant->node == journey.node ? offset : rail.length - offset;
			if (blocker < 0.0 || relative < blocker)
				blocker = relative;
		}
	}
	if (!arrival && now - journey.lastSample < k_sampleInterval && state == journey.lastState)
		return;
	const TravelSample snapshot = {now - journey.train.departure, journey.node,
		rail.other(journey.node), journey.distances[journey.leg + 1] + (rail.length - travelled),
		rail.length, travelled, blocker, state};
	for (ITravelObserver *observer : m_observers)
		observer->update(journey.train, snapshot);
	journey.lastSample = now;
	journey.lastState = state;
}

Seconds Simulation::nextUpdate(const Journey &journey, Seconds now) const
{
	if (journey.finished)
		return k_noUpdate;
	if (journey.train.departure > now)
		return journey.train.departure;
	Seconds next = journey.lastSample + k_sampleInterval;
	if (!journey.onRail)
	{
		if (journey.stationEventEnd > now)
			next = std::min(next, journey.stationEventEnd);
		if (journey.ready > now)
			next = std::min(next, journey.ready);
		return next;
	}
	const Motion motion(journey.train, m_network.getRail(journey.route[journey.leg]));
	const Seconds changes[] = {journey.movingAt,
		journey.movingAt + motionSeconds(motion.accelerationEnd()),
		journey.movingAt + motionSeconds(motion.brakingStart()), journey.arriveAt};
	for (Seconds change : changes)
	{
		if (change > now)
			next = std::min(next, change);
	}
	return next;
}

void Simulation::printAverages(const std::vector<Journey> &journeys) const
{
	typedef std::pair<Index, Index> Endpoints;
	struct Average
	{
		double total = 0.0;
		Index count = 0;
	};
	std::map<Endpoints, Average> averages;
	for (const Journey &journey : journeys)
	{
		Average &average = averages[Endpoints(journey.train.from, journey.train.to)];
		average.total += static_cast<double>(journey.arriveAt - journey.train.departure);
		++average.count;
	}
	std::cout << "Average travel time\n";
	for (const auto &entry : averages)
	{
		const Average &average = entry.second;
		const Seconds elapsed = static_cast<Seconds>(average.total / average.count);
		std::cout << m_network.getName(entry.first.first) << " -> "
			<< m_network.getName(entry.first.second) << " : " << formatTime(elapsed, "m")
			<< " (" << average.count << (average.count == 1 ? " trip)\n" : " trips)\n");
	}
}

void Simulation::run(const std::vector<Train> &trains)
{
	std::vector<Journey> journeys;
	plan(journeys, trains);
	Seconds now = k_noUpdate;
	for (const Train &train : trains)
		now = std::min(now, train.departure);
	while (now != k_noUpdate)
	{
		for (Journey &journey : journeys)
		{
			if (journey.onRail && journey.arriveAt == now)
				arrive(journey, now);
		}
		dispatch(journeys, now);
		Seconds next = k_noUpdate;
		for (Journey &journey : journeys)
		{
			if (!journey.finished && journey.train.departure <= now)
				sample(journey, now);
			next = std::min(next, nextUpdate(journey, now));
		}
		now = next;
	}
	printAverages(journeys);
}
