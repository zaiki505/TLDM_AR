#pragma once

// AUTO-GENERATED from Content/Data/Exhibits.json.
// Used only as a fallback when the JSON file cannot be read at runtime.
// Edit Content/Data/Exhibits.json, not this file.

static const char* TldmDefaultExhibitsJson =
R"TLDMJSON({
	"exhibits": [
		{
			"id": "patrol-vessel",
			"name": "RMN Patrol Vessel",
			"shortName": "Patrol Vessel",
			"category": "Ships",
			"era": "Coastal patrol fleet",
			"role": "Coastal patrol and maritime security in the Straits of Malacca",
			"summary": "Patrol vessels are the everyday workhorses of the Royal Malaysian Navy. They guard the Straits of Malacca, one of the busiest shipping lanes in the world, and respond to piracy, smuggling and search and rescue calls. TEAM NOTE: replace this text with the service record of the exact vessel your group models.",
			"modelKind": "Ship",
			"variant": "Patrol",
			"meshPath": "",
			"meshScale": 1.0,
			"meshOffset": {
				"x": 0,
				"y": 0,
				"z": 0
			},
			"meshRotation": {
				"pitch": 0,
				"yaw": 0,
				"roll": 0
			},
			"rotorMeshPath": "",
			"rotorOffset": {
				"x": 0,
				"y": 0,
				"z": 0
			},
			"hotspots": [
				{
					"title": "Bridge",
					"body": "The command centre of the ship. The captain and the officer of the watch steer, navigate and coordinate the crew from here, with a clear view over the bow.",
					"offset": {
						"x": 5,
						"y": 0,
						"z": 28
					},
					"animation": "Pulse",
					"quiz": {
						"question": "Who steers and coordinates the ship from the bridge?",
						"choices": [
							"The engineers in the engine room",
							"The captain and the officer of the watch",
							"The gun crew on the forward deck"
						],
						"answer": 1,
						"points": 100
					}
				},
				{
					"title": "Radar Mast",
					"body": "The rotating radar on the mast scans the horizon for ships, aircraft and coastline. Use the Radar control to see it sweep.",
					"offset": {
						"x": -2,
						"y": 0,
						"z": 39
					},
					"animation": "Radar",
					"quiz": {
						"question": "What does the rotating radar on the mast scan for?",
						"choices": [
							"Ships, aircraft and coastline",
							"Fish below the hull",
							"The temperature of the sea"
						],
						"answer": 0,
						"points": 100
					}
				},
				{
					"title": "Main Gun",
					"body": "The forward deck gun is the main weapon of the vessel. It is used for warning shots, defence against small fast boats and naval gunfire support.",
					"offset": {
						"x": 21,
						"y": 0,
						"z": 20
					},
					"animation": "Gun",
					"quiz": {
						"question": "Which of these is a job of the forward deck gun?",
						"choices": [
							"Measuring the depth of the sea",
							"Launching the lifeboats",
							"Defence against small fast boats"
						],
						"answer": 2,
						"points": 100
					}
				},
				{
					"title": "Hull",
					"body": "A steel hull shaped for speed and stability in coastal waters. The red band below the waterline is anti-fouling paint that stops marine growth.",
					"offset": {
						"x": -8,
						"y": 9,
						"z": 9
					},
					"animation": "Pulse",
					"quiz": {
						"question": "Why is the band below the waterline painted red?",
						"choices": [
							"It shows the ship belongs to the navy",
							"It is anti-fouling paint that stops marine growth",
							"It helps the ship go faster"
						],
						"answer": 1,
						"points": 100
					}
				},
				{
					"title": "Sonar",
					"body": "Sonar sends sound pulses through the water and listens for echoes to detect underwater objects. Use the Sonar control to trigger a pulse. Shown here as a simulation.",
					"offset": {
						"x": 33,
						"y": 0,
						"z": 6
					},
					"animation": "Sonar",
					"quiz": {
						"question": "How does sonar find objects under the water?",
						"choices": [
							"It sends sound pulses and listens for echoes",
							"It shines a bright light into the water",
							"It sends a diver down to look"
						],
						"answer": 0,
						"points": 100
					}
				}
			],
			"mission": {
				"title": "Harbour Patrol",
				"goal": "Steer through the four channel buoys in order, then switch on the radar and close in on the target ship.",
				"timeLimit": 120,
				"points": 300,
				"timeBonus": 200,
				"steps": [
					{
						"type": "Reach",
						"label": "Pass buoy 1",
						"location": {
							"x": 60,
							"y": -25,
							"z": 0
						},
						"radius": 18
					},
					{
						"type": "Reach",
						"label": "Pass buoy 2",
						"location": {
							"x": 20,
							"y": -75,
							"z": 0
						},
						"radius": 18
					},
					{
						"type": "Reach",
						"label": "Pass buoy 3",
						"location": {
							"x": -50,
							"y": -40,
							"z": 0
						},
						"radius": 18
					},
					{
						"type": "Reach",
						"label": "Pass buoy 4",
						"location": {
							"x": -40,
							"y": 40,
							"z": 0
						},
						"radius": 18
					},
					{
						"type": "Radar",
						"label": "Radar on, then close in on the target ship",
						"location": {
							"x": 50,
							"y": 60,
							"z": 0
						},
						"radius": 45
					}
				]
			}
		},
		{
			"id": "westland-wasp",
			"name": "Westland Wasp HAS.1",
			"shortName": "Wasp",
			"category": "Aviation",
			"era": "Shipborne helicopter",
			"role": "Light anti-submarine helicopter operated from frigates",
			"summary": "The Westland Wasp is a small British helicopter designed to fly from the decks of frigates. The Royal Malaysian Navy used the Wasp for its early shipborne aviation, and an example is displayed inside the museum. TEAM NOTE: confirm service dates with the museum label.",
			"modelKind": "Helicopter",
			"variant": "Wasp",
			"meshPath": "",
			"meshScale": 1.0,
			"meshOffset": {
				"x": 0,
				"y": 0,
				"z": 0
			},
			"meshRotation": {
				"pitch": 0,
				"yaw": 0,
				"roll": 0
			},
			"rotorMeshPath": "",
			"rotorOffset": {
				"x": 2,
				"y": 0,
				"z": 32
			},
			"hotspots": [
				{
					"title": "Main Rotor",
					"body": "Four rotor blades provide lift. The blades fold back so the helicopter fits inside the small hangar of a frigate. Use Start rotor to spin them up.",
					"offset": {
						"x": 2,
						"y": 0,
						"z": 37
					},
					"animation": "Rotor",
					"quiz": {
						"question": "Why can the Wasp's rotor blades fold back?",
						"choices": [
							"To fly faster in a straight line",
							"So the helicopter fits inside a frigate's small hangar",
							"To land on water"
						],
						"answer": 1,
						"points": 100
					}
				},
				{
					"title": "Cockpit",
					"body": "A compact cockpit for the pilot and an observer, with large windows for spotting surface contacts at sea.",
					"offset": {
						"x": 14,
						"y": 0,
						"z": 26
					},
					"animation": "Pulse",
					"quiz": {
						"question": "Who sits in the Wasp's compact cockpit?",
						"choices": [
							"The pilot and an observer",
							"A crew of six",
							"Only the pilot"
						],
						"answer": 0,
						"points": 100
					}
				},
				{
					"title": "Tail Rotor",
					"body": "The tail rotor stops the body from spinning against the main rotor and lets the pilot turn left and right.",
					"offset": {
						"x": -33,
						"y": 5,
						"z": 29
					},
					"animation": "Rotor",
					"quiz": {
						"question": "What does the tail rotor do?",
						"choices": [
							"It lifts the helicopter off the deck",
							"It powers the radio",
							"It stops the body spinning and lets the pilot turn"
						],
						"answer": 2,
						"points": 100
					}
				},
				{
					"title": "Undercarriage",
					"body": "Four castoring wheels make it easier to move the helicopter around a pitching deck and to land safely in rough seas.",
					"offset": {
						"x": 10,
						"y": 11,
						"z": 5
					},
					"animation": "Pulse",
					"quiz": {
						"question": "Why does the Wasp have four castoring wheels?",
						"choices": [
							"To drive along roads to the airfield",
							"To move around and land safely on a pitching deck",
							"To carry extra fuel"
						],
						"answer": 1,
						"points": 100
					}
				},
				{
					"title": "Weapon Station",
					"body": "Hardpoints on the fuselage allowed the Wasp to carry a lightweight torpedo against submarines.",
					"offset": {
						"x": 2,
						"y": -13,
						"z": 11
					},
					"animation": "Pulse",
					"quiz": {
						"question": "What could the Wasp carry on its fuselage hardpoints?",
						"choices": [
							"A lightweight torpedo against submarines",
							"A large deck gun",
							"A lifeboat"
						],
						"answer": 0,
						"points": 100
					}
				}
			],
			"mission": {
				"title": "Deck Landing",
				"goal": "Take off, hover over the marker for three seconds, then land back on the flight deck.",
				"timeLimit": 90,
				"points": 300,
				"timeBonus": 200,
				"steps": [
					{
						"type": "TakeOff",
						"label": "Raise the throttle to take off",
						"minAltitude": 15
					},
					{
						"type": "Hover",
						"label": "Hover over the marker",
						"location": {
							"x": 55,
							"y": 30,
							"z": 0
						},
						"radius": 15,
						"minAltitude": 15,
						"holdSeconds": 3
					},
					{
						"type": "Land",
						"label": "Fly back, set throttle to STOP and tap Land",
						"location": {
							"x": 0,
							"y": 0,
							"z": 0
						},
						"radius": 18
					}
				]
			}
		},
		{
			"id": "twin-pioneer-fm1064",
			"name": "Scottish Aviation Twin Pioneer CC Mk1",
			"shortName": "Twin Pioneer",
			"category": "Aviation",
			"era": "RMAF (TUDM) FM1064 Lang Rajawali, delivered 1962",
			"role": "Short take-off and landing (STOL) transport for troops, cargo and casualty evacuation",
			"summary": "The Twin Pioneer is a British STOL transport built by Scottish Aviation at Prestwick. A large high-lift wing with leading-edge slats and Fowler flaps let it operate from short, rough jungle airstrips. FM1064, named Lang Rajawali, was delivered to the Royal Malaysian Air Force on 18 January 1962 and was one of the air force's earliest aircraft. It is preserved on display in Melaka. TEAM NOTE: some records list FM1064 as a Series 3 airframe; confirm the mark with the museum label.",
			"modelKind": "Plane",
			"variant": "TwinPioneer",
			"meshPath": "",
			"meshScale": 1.0,
			"meshOffset": {
				"x": 0,
				"y": 0,
				"z": 0
			},
			"meshRotation": {
				"pitch": 0,
				"yaw": 0,
				"roll": 0
			},
			"rotorMeshPath": "",
			"rotorOffset": {
				"x": 0,
				"y": 0,
				"z": 0
			},
			"hotspots": [
				{
					"title": "Cockpit",
					"body": "Pilot and co-pilot sit high in the nose, with large windows for judging short landings on small airstrips.",
					"offset": {
						"x": 19,
						"y": 0,
						"z": 22
					},
					"animation": "Pulse",
					"quiz": {
						"question": "Why do the pilots sit high in the nose with large windows?",
						"choices": [
							"To keep the cabin cool",
							"To watch the cargo being loaded",
							"To judge short landings on small airstrips"
						],
						"answer": 2,
						"points": 100
					}
				},
				{
					"title": "High-Lift Wing",
					"body": "A 23.3 m wing with leading-edge slats and Fowler flaps creates lift at low speed, so the aircraft can take off and land in very short distances. Use the Flaps control to lower them.",
					"offset": {
						"x": 2,
						"y": 30,
						"z": 26
					},
					"animation": "Flaps",
					"quiz": {
						"question": "What lets the Twin Pioneer take off and land in a very short distance?",
						"choices": [
							"Leading-edge slats and Fowler flaps",
							"Jet engines under the wings",
							"Retractable wheels"
						],
						"answer": 0,
						"points": 100
					}
				},
				{
					"title": "Alvis Leonides Engines",
					"body": "Two Alvis Leonides nine-cylinder radial piston engines drive the propellers. The Twin Pioneer was one of the last British aircraft built with radial engines. Use Start engines to spin them up.",
					"offset": {
						"x": 12,
						"y": 14,
						"z": 26
					},
					"animation": "Rotor",
					"quiz": {
						"question": "What kind of engines drive the Twin Pioneer's propellers?",
						"choices": [
)TLDMJSON"
R"TLDMJSON(							"Two jet engines",
							"Two Alvis Leonides radial piston engines",
							"One turboprop engine"
						],
						"answer": 1,
						"points": 100
					}
				},
				{
					"title": "Triple Tail Fins",
					"body": "Three fins and rudders give strong control at the slow speeds used for short take-offs and landings.",
					"offset": {
						"x": -38,
						"y": 16,
						"z": 30
					},
					"animation": "Pulse",
					"quiz": {
						"question": "Why does the aircraft have three tail fins?",
						"choices": [
							"To carry more fuel",
							"To give strong control at slow speeds",
							"To store the radio aerials"
						],
						"answer": 1,
						"points": 100
					}
				},
				{
					"title": "Fixed Undercarriage",
					"body": "A sturdy fixed main undercarriage and a tail wheel handle rough, unprepared strips without the weight of retracting gear.",
					"offset": {
						"x": 6,
						"y": 15,
						"z": 4
					},
					"animation": "Pulse",
					"quiz": {
						"question": "Why is the undercarriage fixed instead of folding away?",
						"choices": [
							"It handles rough strips without the weight of retracting gear",
							"It makes the aircraft faster",
							"It lets the aircraft land on water"
						],
						"answer": 0,
						"points": 100
					}
				}
			],
			"mission": {
				"title": "Short Field Landing",
				"goal": "Take off, fly through the four aerial markers in order, then land and stop inside the short strip.",
				"timeLimit": 150,
				"points": 300,
				"timeBonus": 200,
				"steps": [
					{
						"type": "Reach",
						"label": "Fly through marker 1",
						"location": {
							"x": 90,
							"y": -20,
							"z": 30
						},
						"radius": 22,
						"minAltitude": 12
					},
					{
						"type": "Reach",
						"label": "Fly through marker 2",
						"location": {
							"x": 20,
							"y": -85,
							"z": 30
						},
						"radius": 22,
						"minAltitude": 12
					},
					{
						"type": "Reach",
						"label": "Fly through marker 3",
						"location": {
							"x": -75,
							"y": -20,
							"z": 30
						},
						"radius": 22,
						"minAltitude": 12
					},
					{
						"type": "Reach",
						"label": "Fly through marker 4",
						"location": {
							"x": -30,
							"y": 60,
							"z": 30
						},
						"radius": 22,
						"minAltitude": 12
					},
					{
						"type": "Land",
						"label": "Tap Land, then stop inside the strip",
						"location": {
							"x": 0,
							"y": 0,
							"z": 0
						},
						"radius": 30
					}
				]
			}
		}
	],
	"skins": [
		{
			"id": "navy-grey",
			"name": "Navy Grey",
			"points": 0,
			"primary": "#6B7682",
			"secondary": "#C9CED4",
			"materials": {}
		},
		{
			"id": "camouflage",
			"name": "Camouflage",
			"points": 300,
			"primary": "#4F5B3A",
			"secondary": "#8A7F55",
			"materials": {}
		},
		{
			"id": "ceremonial-white",
			"name": "Ceremonial White",
			"points": 700,
			"primary": "#F2F0EA",
			"secondary": "#1F3A68",
			"materials": {}
		},
		{
			"id": "gold",
			"name": "Gold",
			"points": 1200,
			"primary": "#C9A24A",
			"secondary": "#2A2A2A",
			"materials": {}
		}
	]
})TLDMJSON";
