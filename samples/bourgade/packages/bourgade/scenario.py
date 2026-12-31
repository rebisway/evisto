"""Scenario presets and explicit victory checks for the same city simulation."""

SCENARIOS = {
    "classic":("Classic city",3500),
    "budget":("Balanced budget",3200),
    "quality":("Livable city",4600),
    "rail":("Rail corridor",5500),
}


def missions(city):
    """Return labels, current values and targets for the active scenario."""
    common = [("Residents",city.population,city.goal),("Populated banks",city.populated_banks,2)]
    if city.scenario=="budget":
        streak = 0
        for month in reversed(city.finance.ledger):
            if month["balance"]<0:
                break
            streak += 1
        return common+[("Balanced months in a row",streak,3),("Treasury",city.cash,500)]
    if city.scenario=="quality":
        return common+[("Quality of life",city.quality.average(city),72),
                       ("Enrolled",sum(city.education.enrolled.values()),min(48,city.goal//6))]
    if city.scenario=="rail":
        return common+[("Rail passengers",sum(city.rail.riders.values()),min(160,city.goal//3)),
                       ("Goods by rail",city.freight.rail_delivered,24)]
    return common
