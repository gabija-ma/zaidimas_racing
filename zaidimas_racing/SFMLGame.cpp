// ===== Paleidimas ir failai =====
// Run: sukuria langa ir suka pagrindini cikla (ivestis, logika, garsas, piesimas)
// LoadResources: randa assets aplanka, ikelia srifta, paveikslus ir garsus
// LoadHighScore: nuskaito rekorda ir 10 geriausiu rezultatu su pasiekimo laiku
// SaveHighScore: iraso rekorda ir rezultatu sarasa su laiko zymomis
// RecordScores: prideda zaideju taskus ir pasiekimo laika, surusiuoja ir palieka 10 geriausiu
// LoadWallet: nuskaito monetas ir nupirktas masinas
// SaveWallet: iraso monetas ir nupirktas masinas

// ===== Parduotuve =====
// CarPrice: grazina masinos kaina
// SpendCoins: nuskaiciuoja monetas, jei ju uztenka
// BuySelectedCar: nuperka ir iskart parenka masina
// SelectOwnedCar: perjungia tik tarp jau turimu masinu

// ===== Zaidimo eiga =====
// StartGame: atstato viska naujam zaidimui
// StartNextRound: naujas raundas, bet raundu pergales islieka
// ProcessEvents: apdoroja klavisus pagal busena (meniu, shop, zaidimas ir t. t.)
//    viduje: persokti i priesininko kelio puse kainuoja monetu
// Update: vieno kadro logika
//    1) laikmaciai ir kuras
//    2) objektu judejimas ir juostos keitimas po posukio signalo
//    3) susidurimai (tikrinamas visas nueitas kelias, kad objektas "nepraskristu")
//    4) nauju objektu kurimas, taskai, pabaigos tikrinimas
// SpawnObject: kiekvienam zaidejui sukuria kliuti arba bonusa kitoje juostoje
//    nei praeita karta; kuras garantuojamas, jei seniai jo nebuvo
// UsePrank: uz monetas 1.5 s uzblokuoja priesininko valdyma
// HandleObstacleHit: atima gyvybe, trumpai sustabdo ir apsaugo zaideja
// InitializePlayerLives: nustato gyvybes pagal masina

// ===== Skaiciavimai =====
// ActiveLaneCount: juostu skaicius pagal rezima
// GetPlayerLane: zaidejo juosta
// RoadLeft: kairio kelio krasto X, kad kelias butu centre
// LaneCenter: juostos vidurio X
// PlayerCarY: zaidejo masinos Y
// ObstacleSize: kliuties dydis, apribotas min ir max auksciu
// ObjectSpeed: greitis auga kas 5 s, boost metu x1.7
// SpawnInterval: laikas tarp nauju objektu pagal sunkuma
// CurrentLanePosition: objekto padetis tarp juostu
// FormatRecordTime: Unix laika parodo kaip vietini data ir laika


#define NOMINMAX
#include <Windows.h>

#include "SFMLGame.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <iomanip>
#include <sstream>
#include <stdexcept>

void SFMLGame::Run()
{
	window.create(sf::VideoMode(1400, 1050), "Racing Game", sf::Style::Close);
	window.setFramerateLimit(60);
	LoadResources();
	LoadHighScore();

	while (window.isOpen())
	{
		ProcessEvents();
		Update();
		UpdateAudio();
		Draw();
	}
}

void SFMLGame::LoadResources()
{
	std::vector<std::filesystem::path> assetDirectories;
	assetDirectories.push_back(std::filesystem::current_path() / "assets");

	std::wstring executablePath(32768, L'\0');
	const DWORD pathLength = GetModuleFileNameW(nullptr, executablePath.data(), static_cast<DWORD>(executablePath.size()));
	if (pathLength > 0 && pathLength < executablePath.size())
	{
		executablePath.resize(pathLength);
		const std::filesystem::path executableDirectory = std::filesystem::path(executablePath).parent_path();
		saveFile = executableDirectory / "racing_data.txt";
		assetDirectories.push_back(executableDirectory / "assets");
		assetDirectories.push_back(executableDirectory.parent_path() / "zaidimas_racing" / "assets");
	}

	for (const auto& directory : assetDirectories)
	{
		if (std::filesystem::is_regular_file(directory / "ChildHood.ttf") &&
			std::filesystem::is_regular_file(directory / "car1.png") &&
			std::filesystem::is_regular_file(directory / "obs1.png"))
		{
			assetDirectory = directory;
			break;
		}
	}

	if (assetDirectory.empty())
	{
		throw std::runtime_error("Neradau assets aplanko su ChildHood.ttf, car1.png ir obs1.png. "
			"Patikrink zaidimas_racing\\assets aplanka.");
	}

	if (!font.loadFromFile((assetDirectory / "ChildHood.ttf").string()))
	{
		throw std::runtime_error("Nepavyko uzkrauti assets\\ChildHood.ttf srifto.");
	}
	if (!coinTexture.loadFromFile((assetDirectory / "coin.png").string()))
	{
		throw std::runtime_error("Nepavyko uzkrauti assets\\coin.png.");
	}

	if (!engineBuffer.loadFromFile((assetDirectory / "engine.wav").string()) ||
		!coinSoundBuffer.loadFromFile((assetDirectory / "coin.wav").string()) ||
		!boostSoundBuffer.loadFromFile((assetDirectory / "boost.wav").string()) ||
		!hitSoundBuffer.loadFromFile((assetDirectory / "hit.wav").string()) ||
		!fuelSoundBuffer.loadFromFile((assetDirectory / "fuel.wav").string()))
	{
		throw std::runtime_error("Nepavyko uzkrauti garso failu is assets aplanko.");
	}

	engineSound.setBuffer(engineBuffer);
	engineSound.setLoop(true);
	engineSound.setVolume(22.f);
	coinSound.setBuffer(coinSoundBuffer);
	coinSound.setVolume(65.f);
	boostSound.setBuffer(boostSoundBuffer);
	boostSound.setVolume(70.f);
	hitSound.setBuffer(hitSoundBuffer);
	hitSound.setVolume(60.f);
	fuelSound.setBuffer(fuelSoundBuffer);
	fuelSound.setVolume(70.f);

	for (std::size_t index = 1; index <= 5; ++index)
	{
		const auto file = assetDirectory / ("car" + std::to_string(index) + ".png");
		if (!std::filesystem::is_regular_file(file))
		{
			break;
		}
		carTextures.emplace_back();
		if (!carTextures.back().loadFromFile(file.string()))
		{
			throw std::runtime_error("Nepavyko uzkrauti " + file.string());
		}
	}

	for (std::size_t index = 1; ; ++index)
	{
		const auto file = assetDirectory / ("obs" + std::to_string(index) + ".png");
		if (!std::filesystem::is_regular_file(file))
		{
			break;
		}
		obstacleTextures.emplace_back();
		if (!obstacleTextures.back().loadFromFile(file.string()))
		{
			throw std::runtime_error("Nepavyko uzkrauti " + file.string());
		}
	}

	if (carTextures.empty() || obstacleTextures.empty())
	{
		throw std::runtime_error("Aplanke assets reikia bent car1.png ir obs1.png failu.");
	}

	if (saveFile.empty())
	{
		saveFile = assetDirectory.parent_path() / "racing_data.txt";
	}
	ownedCars.assign(carTextures.size(), false);
	ownedCars[0] = true;
	LoadWallet();

	if (!carTextures.empty())
	{
		carSprite.setTexture(carTextures.front());
	}
	obstacleSprite.setScale(0.55f, 0.55f);
	coinSprite.setTexture(coinTexture);
	const sf::Vector2u coinSize = coinTexture.getSize();
	const float coinScale = 110.f / static_cast<float>(std::max(coinSize.x, coinSize.y));
	coinSprite.setScale(coinScale, coinScale);

	random.seed(static_cast<unsigned>(std::random_device{}()));
}

void SFMLGame::LoadHighScore()
{
	std::ifstream highScoreInput(saveFile.parent_path() / "highscore.txt");
	if (highScoreInput)
	{
		highScoreInput >> highScore;
		if (!highScoreInput || highScore < 0)
		{
			highScore = 0;
		}
	}

	std::ifstream recordsInput(saveFile.parent_path() / "records.txt");
	std::string fileFormat;
	if (recordsInput >> fileFormat)
	{
		if (fileFormat == "RACING_RECORDS_V2")
		{
			ScoreRecord record;
			while (recordsInput >> record.score >> record.achievedAt)
			{
				if (record.score >= 0 && record.achievedAt >= 0)
				{
					records.push_back(record);
				}
			}
		}
		else
		{
			// Senas failas turejo tik taskus, todel jo laiko atkurti neimanoma.
			recordsInput.clear();
			recordsInput.seekg(0);
			int score = 0;
			while (recordsInput >> score)
			{
				if (score >= 0)
				{
					records.push_back(ScoreRecord{ score, 0 });
				}
			}
		}
	}
	std::sort(records.begin(), records.end(), [](const ScoreRecord& first, const ScoreRecord& second)
	{
		return first.score > second.score;
	});
	if (records.size() > 10)
	{
		records.resize(10);
	}
	if (records.empty() && highScore > 0)
	{
		records.push_back(ScoreRecord{ highScore, 0 });
	}
}

void SFMLGame::SaveHighScore()
{
	std::ofstream output(saveFile.parent_path() / "highscore.txt", std::ios::trunc);
	if (!output)
	{
		throw std::runtime_error("Nepavyko issaugoti rekordo.");
	}
	output << highScore;

	std::ofstream recordsOutput(saveFile.parent_path() / "records.txt", std::ios::trunc);
	if (!recordsOutput)
	{
		throw std::runtime_error("Nepavyko issaugoti rezultatu sienos.");
	}
	// V2 eiluteje saugomas rezultatas ir jo pasiekimo laikas Unix sekundemis.
	recordsOutput << "RACING_RECORDS_V2\n";
	for (const ScoreRecord& record : records)
	{
		recordsOutput << record.score << ' ' << record.achievedAt << '\n';
	}
}

void SFMLGame::RecordScores()
{
	const int playerCount = gameMode == GameMode::Multiplayer ? 2 : 1;
	const std::time_t achievedAt = std::time(nullptr);
	for (int playerIndex = 0; playerIndex < playerCount; ++playerIndex)
	{
		if (players[playerIndex].score > 0)
		{
			records.push_back(ScoreRecord{ players[playerIndex].score, achievedAt });
			highScore = std::max(highScore, players[playerIndex].score);
		}
	}
	std::sort(records.begin(), records.end(), [](const ScoreRecord& first, const ScoreRecord& second)
	{
		return first.score > second.score;
	});
	if (records.size() > 10)
	{
		records.resize(10);
	}
	SaveHighScore();
}

int SFMLGame::CarPrice(std::size_t car) const
{
	static constexpr std::array<int, 5> prices{ 0, 50, 100, 175, 250 };
	return car < prices.size() ? prices[car] : prices.back();
}

void SFMLGame::LoadWallet()
{
	std::ifstream input(saveFile);
	if (!input)
	{
		return;
	}

	input >> walletCoins;
	if (!input || walletCoins < 0)
	{
		walletCoins = 0;
		return;
	}

	for (std::size_t car = 0; car < ownedCars.size(); ++car)
	{
		int owned = 0;
		if (!(input >> owned))
		{
			break;
		}
		ownedCars[car] = car == 0 || owned != 0;
	}
}

void SFMLGame::SaveWallet() const
{
	std::ofstream output(saveFile, std::ios::trunc);
	if (!output)
	{
		throw std::runtime_error("Nepavyko issaugoti coins ir masinu duomenu.");
	}

	output << walletCoins << '\n';
	for (bool owned : ownedCars)
	{
		output << (owned ? 1 : 0) << ' ';
	}
}

bool SFMLGame::SpendCoins(int amount)
{
	if (walletCoins < amount)
	{
		return false;
	}

	walletCoins -= amount;
	SaveWallet();
	return true;
}

void SFMLGame::BuySelectedCar()
{
	if (shopCar >= ownedCars.size() || ownedCars[shopCar])
	{
		return;
	}

	const int price = CarPrice(shopCar);
	if (walletCoins >= price)
	{
		walletCoins -= price;
		ownedCars[shopCar] = true;
		selectedCars[shopPlayer] = shopCar;
		SaveWallet();
	}
}

void SFMLGame::StartGame()
{
	state = State::Playing;
	players = {};
	players[0].lane = 1;
	players[1].lane = 4;
	InitializePlayerLives();
	roundWins = {};
	roundNumber = 1;
	roundWinner = -1;
	gameOverPlayer = -1;
	lastSpawnedLanes = { -1, -1 };
	lastFuelSpawnTimes = { 0.f, 0.f };
	gameElapsedSeconds = 0.f;
	weather = Weather::Clear;
	weatherChangeTimer = 18.f;
	objects.clear();
	clock.restart();
	spawnClock.restart();
}

void SFMLGame::StartNextRound()
{
	players = {};
	players[0].lane = 1;
	players[1].lane = 4;
	InitializePlayerLives();
	lastSpawnedLanes = { -1, -1 };
	lastFuelSpawnTimes = { 0.f, 0.f };
	gameElapsedSeconds = 0.f;
	weather = Weather::Clear;
	weatherChangeTimer = 18.f;
	objects.clear();
	++roundNumber;
	state = State::Playing;
	clock.restart();
	spawnClock.restart();
}

void SFMLGame::ProcessEvents()
{
	sf::Event event;
	while (window.pollEvent(event))
	{
		if (event.type == sf::Event::Closed)
		{
			window.close();
		}

		if (event.type != sf::Event::KeyPressed)
		{
			continue;
		}

		if (event.key.code == sf::Keyboard::Escape)
		{
			if (state == State::Playing || state == State::Paused)
			{
				state = State::Menu;
			}
			else if (state == State::Shop || state == State::ResetConfirm || state == State::Leaderboard)
			{
				state = State::Menu;
			}
			else if (state == State::RoundOver)
			{
				state = State::GameOver;
			}
			else if (state == State::GameOver)
			{
				state = State::Menu;
			}
			else
			{
				window.close();
			}
		}
		else if (state == State::Menu)
		{
			if (event.key.code == sf::Keyboard::Enter)
			{
				StartGame();
			}
			else if (event.key.code == sf::Keyboard::Num1)
			{
				gameMode = GameMode::Solo;
			}
			else if (event.key.code == sf::Keyboard::Num2)
			{
				gameMode = GameMode::Multiplayer;
			}
			else if (event.key.code == sf::Keyboard::E)
			{
				difficulty = Difficulty::Easy;
			}
			else if (event.key.code == sf::Keyboard::M)
			{
				difficulty = Difficulty::Medium;
			}
			else if (event.key.code == sf::Keyboard::H)
			{
				difficulty = Difficulty::Hard;
			}
			else if (event.key.code == sf::Keyboard::S)
			{
				state = State::Shop;
				shopPlayer = 0;
				shopCar = selectedCars[0];
			}
			else if (event.key.code == sf::Keyboard::L)
			{
				state = State::Leaderboard;
			}
			else if (event.key.code == sf::Keyboard::R)
			{
				state = State::ResetConfirm;
			}
			else if (event.key.code == sf::Keyboard::A)
			{
				SelectOwnedCar(0, -1);
			}
			else if (event.key.code == sf::Keyboard::D)
			{
				SelectOwnedCar(0, 1);
			}
			else if (gameMode == GameMode::Multiplayer && event.key.code == sf::Keyboard::Left)
			{
				SelectOwnedCar(1, -1);
			}
			else if (gameMode == GameMode::Multiplayer && event.key.code == sf::Keyboard::Right)
			{
				SelectOwnedCar(1, 1);
			}
		}
		else if (state == State::Shop)
		{
			if (event.key.code == sf::Keyboard::Tab && gameMode == GameMode::Multiplayer)
			{
				shopPlayer = 1 - shopPlayer;
				shopCar = selectedCars[shopPlayer];
			}
			else if (event.key.code == sf::Keyboard::A || event.key.code == sf::Keyboard::Left)
			{
				shopCar = (shopCar + carTextures.size() - 1) % carTextures.size();
			}
			else if (event.key.code == sf::Keyboard::D || event.key.code == sf::Keyboard::Right)
			{
				shopCar = (shopCar + 1) % carTextures.size();
			}
			else if (event.key.code == sf::Keyboard::B)
			{
				BuySelectedCar();
			}
			else if (event.key.code == sf::Keyboard::Enter && ownedCars[shopCar])
			{
				selectedCars[shopPlayer] = shopCar;
			}
		}
		else if (state == State::ResetConfirm && event.key.code == sf::Keyboard::Enter)
		{
			walletCoins = 0;
			SaveWallet();
			state = State::Menu;
		}
		else if (state == State::RoundOver && event.key.code == sf::Keyboard::Enter)
		{
			if (roundNumber < MultiplayerRounds)
			{
				StartNextRound();
			}
			else
			{
				state = State::GameOver;
			}
		}
		else if (state == State::GameOver && event.key.code == sf::Keyboard::Enter)
		{
			StartGame();
		}
		else if (state == State::Playing)
		{
			if (event.key.code == sf::Keyboard::P)
			{
				state = State::Paused;
				continue;
			}

			if ((event.key.code == sf::Keyboard::A || event.key.code == sf::Keyboard::D) &&
				players[0].lives > 0 && players[0].stunTimer <= 0.f && players[0].prankTimer <= 0.f)
			{
				const int direction = event.key.code == sf::Keyboard::A ? -1 : 1;
				const int nextLane = players[0].lane + direction;
				if (nextLane >= 0 && nextLane < ActiveLaneCount() &&
					(gameMode == GameMode::Solo || players[0].lane / SoloLaneCount == nextLane / SoloLaneCount ||
						SpendCoins(LaneChangeCost)))
				{
					players[0].lane = nextLane;
				}
			}
			else if (gameMode == GameMode::Multiplayer &&
				(event.key.code == sf::Keyboard::Left || event.key.code == sf::Keyboard::Right))
			{
				Player& player = players[1];
				if (player.lives > 0 && player.stunTimer <= 0.f && player.prankTimer <= 0.f)
				{
					const int direction = event.key.code == sf::Keyboard::Left ? -1 : 1;
					const int nextLane = player.lane + direction;
					if (nextLane >= 0 && nextLane < MultiplayerLaneCount &&
						(player.lane / SoloLaneCount == nextLane / SoloLaneCount || SpendCoins(LaneChangeCost)))
					{
						player.lane = nextLane;
					}
				}
			}
			else if (gameMode == GameMode::Multiplayer && event.key.code == sf::Keyboard::Q)
			{
				UsePrank(0);
			}
			else if (gameMode == GameMode::Multiplayer && event.key.code == sf::Keyboard::RShift)
			{
				UsePrank(1);
			}
		}
		else if (state == State::Paused && event.key.code == sf::Keyboard::P)
		{
			state = State::Playing;
		}
	}
}

int SFMLGame::ActiveLaneCount() const
{
	return gameMode == GameMode::Multiplayer ? MultiplayerLaneCount : SoloLaneCount;
}

int SFMLGame::GetPlayerLane(int playerIndex) const
{
	return players[playerIndex].lane;
}

float SFMLGame::RoadLeft() const
{
	return (static_cast<float>(window.getSize().x) - LaneWidth * ActiveLaneCount()) * 0.5f;
}

float SFMLGame::LaneCenter(int lane) const
{
	return RoadLeft() + LaneWidth * (lane + 0.5f);
}

float SFMLGame::PlayerCarY() const
{
	return static_cast<float>(window.getSize().y) - 295.f;
}

sf::Vector2f SFMLGame::ObstacleSize(std::size_t textureIndex) const
{
	const sf::Vector2u textureSize = obstacleTextures[textureIndex].getSize();
	float scale = ObstacleWidth / static_cast<float>(textureSize.x);
	float height = static_cast<float>(textureSize.y) * scale;
	if (height < MinimumObstacleHeight)
	{
		scale = MinimumObstacleHeight / static_cast<float>(textureSize.y);
		height = MinimumObstacleHeight;
	}
	else if (height > MaximumObstacleHeight)
	{
		scale = MaximumObstacleHeight / static_cast<float>(textureSize.y);
		height = MaximumObstacleHeight;
	}
	return sf::Vector2f(static_cast<float>(textureSize.x) * scale, height);
}

float SFMLGame::CarFuelMultiplier(std::size_t car) const
{
	return car == 1 ? 0.7f : 1.f;
}

int SFMLGame::CarExtraLives(std::size_t car) const
{
	return car == 2 ? 1 : 0;
}

int SFMLGame::CarCoinBonus(std::size_t car) const
{
	return car == 3 ? 1 : 0;
}

float SFMLGame::DifficultySpeedMultiplier() const
{
	switch (difficulty)
	{
	case Difficulty::Easy:
		return 0.8f;
	case Difficulty::Hard:
		return 1.25f;
	default:
		return 1.f;
	}
}

std::string SFMLGame::CarAbility(std::size_t car) const
{
	switch (car)
	{
	case 1:
		return "Kuras -30%";
	case 2:
		return "+1 gyvybe";
	case 3:
		return "+1 coin";
	case 4:
		return "Boost +3 s";
	default:
		return "Standartine";
	}
}

std::string SFMLGame::DifficultyName() const
{
	switch (difficulty)
	{
	case Difficulty::Easy:
		return "EASY";
	case Difficulty::Hard:
		return "HARD";
	default:
		return "MEDIUM";
	}
}

std::string SFMLGame::WeatherName() const
{
	switch (weather)
	{
	case Weather::Rain:
		return "LIETUS";
	case Weather::Night:
		return "NAKTIS";
	default:
		return "SAUSA";
	}
}

std::string SFMLGame::FormatRecordTime(std::time_t timestamp) const
{
	if (timestamp == 0)
	{
		return "Senas rekordas";
	}

	std::tm localTime{};
	if (localtime_s(&localTime, &timestamp) != 0)
	{
		return "Laikas nepasiekiamas";
	}

	std::ostringstream formattedTime;
	formattedTime << std::put_time(&localTime, "%d.%m.%Y %H:%M");
	return formattedTime.str();
}

void SFMLGame::InitializePlayerLives()
{
	for (std::size_t playerIndex = 0; playerIndex < players.size(); ++playerIndex)
	{
		players[playerIndex].lives = StartLives + CarExtraLives(selectedCars[playerIndex]);
	}
}

float SFMLGame::ObjectSpeed(int lane) const
{
	const int speedLevel = static_cast<int>(gameElapsedSeconds / 5.f);
	const float baseSpeed = std::min(1200.f, 500.f + speedLevel * 80.f) * DifficultySpeedMultiplier();
	const int playerIndex = gameMode == GameMode::Multiplayer && lane >= SoloLaneCount ? 1 : 0;
	return players[playerIndex].boostTimer > 0.f ? baseSpeed * 1.7f : baseSpeed;
}

float SFMLGame::SpawnInterval() const
{
	const int speedLevel = static_cast<int>(gameElapsedSeconds / 5.f);
	switch (difficulty)
	{
	case Difficulty::Easy:
		return std::min(1.35f, 0.9f + speedLevel * 0.04f);
	case Difficulty::Hard:
		return std::max(0.42f, 0.52f - speedLevel * 0.012f);
	default:
		return std::min(1.0f, 0.65f + speedLevel * 0.06f);
	}
}

float SFMLGame::CurrentLanePosition(const GameObject& object) const
{
	return object.lanePosition;
}

void SFMLGame::SpawnObject()
{
	std::uniform_int_distribution<std::size_t> obstacle(0, obstacleTextures.size() - 1);
	const int playerCount = gameMode == GameMode::Multiplayer ? 2 : 1;

	for (int playerIndex = 0; playerIndex < playerCount; ++playerIndex)
	{
		const int firstLane = playerIndex == 0 ? 0 : SoloLaneCount;
		const int lastLane = playerIndex == 0 ? SoloLaneCount - 1 : MultiplayerLaneCount - 1;
		GameObject object;
		if (lastSpawnedLanes[playerIndex] >= firstLane && lastSpawnedLanes[playerIndex] <= lastLane)
		{
			std::uniform_int_distribution<int> laneOffset(0, lastLane - firstLane - 1);
			object.lane = firstLane + laneOffset(random);
			if (object.lane >= lastSpawnedLanes[playerIndex])
			{
				++object.lane;
			}
		}
		else
		{
			std::uniform_int_distribution<int> lane(firstLane, lastLane);
			object.lane = lane(random);
		}
		object.y = -150.f;
		object.previousY = object.y;
		object.lanePosition = static_cast<float>(object.lane);
		object.previousLanePosition = object.lanePosition;
		std::uniform_int_distribution<int> objectKind(0, 99);
		const int roll = objectKind(random);
		const int obstacleChance = difficulty == Difficulty::Easy ? 40 :
			(difficulty == Difficulty::Hard ? 58 : 48);
		const int coinChance = difficulty == Difficulty::Easy ? 20 :
			(difficulty == Difficulty::Hard ? 15 : 17);
		const int boostChance = difficulty == Difficulty::Hard ? 12 : 15;
		const int fuelChance = difficulty == Difficulty::Easy ? 20 :
			(difficulty == Difficulty::Hard ? 10 : 15);
		const float guaranteedFuelInterval = difficulty == Difficulty::Easy ? 14.f :
			(difficulty == Difficulty::Hard ? 8.f : 10.f);
		const bool guaranteedFuel = gameElapsedSeconds - lastFuelSpawnTimes[playerIndex] >= guaranteedFuelInterval;
		object.coin = !guaranteedFuel && roll >= obstacleChance && roll < obstacleChance + coinChance;
		object.boost = !guaranteedFuel && roll >= obstacleChance + coinChance &&
			roll < obstacleChance + coinChance + boostChance;
		object.fuel = guaranteedFuel || (!object.coin && !object.boost &&
			roll < obstacleChance + coinChance + boostChance + fuelChance && roll >= obstacleChance + coinChance + boostChance);
		object.scorePowerup = !guaranteedFuel && roll >= 95;
		if (object.fuel)
		{
			lastFuelSpawnTimes[playerIndex] = gameElapsedSeconds;
		}
		else if (!object.coin && !object.boost && !object.scorePowerup)
		{
			object.textureIndex = obstacle(random);
			std::uniform_int_distribution<int> laneChangeRoll(0, 99);
			const int laneChangeChance = difficulty == Difficulty::Easy ? 18 :
				(difficulty == Difficulty::Hard ? 30 : 25);

			if (laneChangeRoll(random) < laneChangeChance)
			{
				std::vector<int> possibleLanes;
				if (object.lane > firstLane)
				{
					possibleLanes.push_back(object.lane - 1);
				}
				if (object.lane < lastLane)
				{
					possibleLanes.push_back(object.lane + 1);
				}
				if (!possibleLanes.empty())
				{
					std::uniform_int_distribution<std::size_t> target(0, possibleLanes.size() - 1);
					object.targetLane = possibleLanes[target(random)];
					object.y = -250.f;
				}
			}
		}
		objects.push_back(object);
		lastSpawnedLanes[playerIndex] = object.lane;
	}
}

void SFMLGame::SelectOwnedCar(int playerIndex, int direction)
{
	std::size_t candidate = selectedCars[playerIndex];
	for (std::size_t attempt = 0; attempt < carTextures.size(); ++attempt)
	{
		candidate = direction < 0
			? (candidate + carTextures.size() - 1) % carTextures.size()
			: (candidate + 1) % carTextures.size();
		if (ownedCars[candidate])
		{
			selectedCars[playerIndex] = candidate;
			return;
		}
	}
}

void SFMLGame::UsePrank(int playerIndex)
{
	const int opponentIndex = 1 - playerIndex;
	if (players[playerIndex].lives <= 0 || players[opponentIndex].lives <= 0 ||
		players[opponentIndex].prankTimer > 0.f || !SpendCoins(PrankCost))
	{
		return;
	}

	players[opponentIndex].prankTimer = 1.5f;
}

void SFMLGame::UpdateWeather(float elapsed)
{
	weatherChangeTimer -= elapsed;
	if (weatherChangeTimer > 0.f)
	{
		return;
	}

	std::uniform_int_distribution<int> nextWeather(0, 2);
	const int currentWeather = static_cast<int>(weather);
	int selectedWeather = nextWeather(random);
	if (selectedWeather == currentWeather)
	{
		selectedWeather = (selectedWeather + 1 + nextWeather(random) % 2) % 3;
	}
	weather = static_cast<Weather>(selectedWeather);
	std::uniform_real_distribution<float> nextChange(18.f, 30.f);
	weatherChangeTimer = nextChange(random);
}

void SFMLGame::DrawWeatherOverlay()
{
	if (weather != Weather::Rain)
	{
		return;
	}

	const float width = static_cast<float>(window.getSize().x);
	const float height = static_cast<float>(window.getSize().y);
	const float rainOffset = gameElapsedSeconds * 420.f;
	sf::VertexArray rain(sf::Lines, 240);
	for (std::size_t index = 0; index < 120; ++index)
	{
		const float x = std::fmod(static_cast<float>(index) * 137.f + rainOffset, width);
		const float y = std::fmod(static_cast<float>(index) * 83.f + rainOffset * 1.4f, height);
		rain[index * 2] = sf::Vertex(sf::Vector2f(x, y), sf::Color(165, 205, 240, 145));
		rain[index * 2 + 1] = sf::Vertex(sf::Vector2f(x - 9.f, y + 22.f), sf::Color(165, 205, 240, 145));
	}
	window.draw(rain);
}

void SFMLGame::HandleObstacleHit(Player& player)
{
	--player.lives;
	player.stunTimer = 0.45f;
	player.blinkTimer = 1.2f;
	player.invulnerability = 1.2f;
}

void SFMLGame::DrawBoostIcon(float x, float y)
{
	sf::CircleShape background(32.f);
	background.setOrigin(32.f, 32.f);
	background.setPosition(x, y);
	background.setFillColor(sf::Color(30, 170, 245));
	background.setOutlineThickness(4.f);
	background.setOutlineColor(sf::Color(190, 245, 255));
	window.draw(background);

	sf::ConvexShape lightning;
	lightning.setPointCount(7);
	lightning.setPoint(0, sf::Vector2f(4.f, -25.f));
	lightning.setPoint(1, sf::Vector2f(19.f, -25.f));
	lightning.setPoint(2, sf::Vector2f(8.f, -5.f));
	lightning.setPoint(3, sf::Vector2f(20.f, -5.f));
	lightning.setPoint(4, sf::Vector2f(-5.f, 26.f));
	lightning.setPoint(5, sf::Vector2f(0.f, 4.f));
	lightning.setPoint(6, sf::Vector2f(-11.f, 4.f));
	lightning.setPosition(x, y);
	lightning.setFillColor(sf::Color::White);
	window.draw(lightning);
}

void SFMLGame::DrawFuelIcon(float x, float y)
{
	sf::RectangleShape can(sf::Vector2f(48.f, 58.f));
	can.setOrigin(24.f, 29.f);
	can.setPosition(x, y);
	can.setFillColor(sf::Color(235, 65, 50));
	can.setOutlineThickness(4.f);
	can.setOutlineColor(sf::Color(255, 235, 205));
	window.draw(can);

	sf::RectangleShape neck(sf::Vector2f(20.f, 11.f));
	neck.setPosition(x - 10.f, y - 38.f);
	neck.setFillColor(sf::Color(235, 65, 50));
	neck.setOutlineThickness(3.f);
	neck.setOutlineColor(sf::Color(255, 235, 205));
	window.draw(neck);

	sf::Text fuelMark("F", font, 30);
	fuelMark.setStyle(sf::Text::Bold);
	fuelMark.setFillColor(sf::Color::White);
	fuelMark.setPosition(x - 10.f, y - 20.f);
	window.draw(fuelMark);
}

void SFMLGame::DrawScorePowerup(float x, float y)
{
	sf::CircleShape glow(34.f);
	glow.setOrigin(34.f, 34.f);
	glow.setPosition(x, y);
	glow.setFillColor(sf::Color(145, 55, 205));
	glow.setOutlineThickness(4.f);
	glow.setOutlineColor(sf::Color(225, 175, 255));
	window.draw(glow);

	sf::ConvexShape star;
	star.setPointCount(10);
	constexpr float pi = 3.14159265f;
	for (std::size_t point = 0; point < 10; ++point)
	{
		const float radius = point % 2 == 0 ? 23.f : 11.f;
		const float angle = -pi / 2.f + static_cast<float>(point) * pi / 5.f;
		star.setPoint(point, sf::Vector2f(32.f + std::cos(angle) * radius,
			32.f + std::sin(angle) * radius));
	}
	star.setPosition(x - 32.f, y - 32.f);
	star.setFillColor(sf::Color(255, 225, 90));
	window.draw(star);

	sf::Text bonus("+", font, 25);
	bonus.setStyle(sf::Text::Bold);
	bonus.setFillColor(sf::Color(70, 40, 100));
	bonus.setPosition(x - 9.f, y - 17.f);
	window.draw(bonus);
}

void SFMLGame::Update()
{
	if (state != State::Playing)
	{
		return;
	}

	const float elapsed = std::min(clock.restart().asSeconds(), 0.1f);
	gameElapsedSeconds += elapsed;
	roadScrollOffset = std::fmod(roadScrollOffset + 520.f * elapsed * DifficultySpeedMultiplier(), 80.f);
	UpdateWeather(elapsed);
	const float difficultyFuelMultiplier = difficulty == Difficulty::Easy ? 0.65f :
		(difficulty == Difficulty::Hard ? 1.35f : 1.f);
	for (int playerIndex = 0; playerIndex < (gameMode == GameMode::Multiplayer ? 2 : 1); ++playerIndex)
	{
		Player& player = players[playerIndex];
		player.stunTimer = std::max(0.f, player.stunTimer - elapsed);
		player.blinkTimer = std::max(0.f, player.blinkTimer - elapsed);
		player.invulnerability = std::max(0.f, player.invulnerability - elapsed);
		player.boostTimer = std::max(0.f, player.boostTimer - elapsed);
		player.prankTimer = std::max(0.f, player.prankTimer - elapsed);
		if (player.lives > 0)
		{
			player.fuel = std::max(0.f, player.fuel - 2.f * elapsed * difficultyFuelMultiplier *
				CarFuelMultiplier(selectedCars[playerIndex]));
			if (player.fuel <= 0.f && player.invulnerability <= 0.f)
			{
				HandleObstacleHit(player);
				player.fuel = 12.f;
				hitSound.play();
			}
		}
	}

	for (GameObject& object : objects)
	{
		object.previousY = object.y;
		object.previousLanePosition = object.lanePosition;
		object.y += ObjectSpeed(object.lane) * elapsed;
		if (object.targetLane >= 0 && !object.turnSignalStarted && object.y >= -180.f)
		{
			object.turnSignalStarted = true;
			object.turnSignalTimer = 0.1f;
		}
		else if (object.turnSignalTimer > 0.f)
		{
			object.turnSignalTimer = std::max(0.f, object.turnSignalTimer - elapsed);
		}
		else if (object.targetLane >= 0 && object.turnSignalStarted)
		{
			if (object.laneChangeTimer <= 0.f)
			{
				object.laneChangeTimer = 0.1f;
			}
			const float laneShift = static_cast<float>(object.targetLane) - object.lanePosition;
			const float laneStep = std::min(std::abs(laneShift), elapsed / 0.1f);
			object.lanePosition += laneShift > 0.f ? laneStep : -laneStep;
			object.laneChangeTimer = std::max(0.f, object.laneChangeTimer - elapsed);
			if (object.laneChangeTimer <= 0.f)
			{
				object.lanePosition = static_cast<float>(object.targetLane);
				object.lane = object.targetLane;
				object.targetLane = -1;
			}
		}
	}

	for (auto it = objects.begin(); it != objects.end();)
	{
		bool objectCollectedOrHit = false;
		for (int playerIndex = 0; playerIndex < (gameMode == GameMode::Multiplayer ? 2 : 1); ++playerIndex)
		{
			Player& player = players[playerIndex];
			if (player.lives <= 0)
			{
				continue;
			}

			const sf::Vector2u carTextureSize = carTextures[selectedCars[playerIndex]].getSize();
			const float carScale = std::min(145.f / carTextureSize.x, 225.f / carTextureSize.y);
			const float carWidth = carTextureSize.x * carScale;
			const float carHeight = carTextureSize.y * carScale;
			const sf::FloatRect carBounds(
				LaneCenter(player.lane) - carWidth * 0.5f,
				PlayerCarY() - (player.boostTimer > 0.f ? 28.f : 0.f),
				carWidth,
				carHeight);

			float objectWidth = 0.f;
			float objectHeight = 0.f;
			if (it->coin)
			{
				objectWidth = coinSprite.getGlobalBounds().width;
				objectHeight = coinSprite.getGlobalBounds().height;
			}
			else if (it->boost || it->scorePowerup)
			{
				objectWidth = 68.f;
				objectHeight = 68.f;
			}
			else if (it->fuel)
			{
				objectWidth = 60.f;
				objectHeight = 70.f;
			}
			else
			{
				const sf::Vector2f obstacleSize = ObstacleSize(it->textureIndex);
				objectWidth = obstacleSize.x;
				objectHeight = obstacleSize.y;
			}

			const float sweptTop = std::min(it->previousY, it->y);
			const float sweptBottom = std::max(it->previousY, it->y) + objectHeight;
			const float firstLanePosition = std::min(it->previousLanePosition, it->lanePosition);
			const float lastLanePosition = std::max(it->previousLanePosition, it->lanePosition);
			const float objectLeft = RoadLeft() + LaneWidth * (firstLanePosition + 0.5f) - objectWidth * 0.5f;
			const float objectRight = RoadLeft() + LaneWidth * (lastLanePosition + 0.5f) + objectWidth * 0.5f;
			const sf::FloatRect objectBounds(objectLeft, sweptTop, objectRight - objectLeft, sweptBottom - sweptTop);
			const bool touchedObject = carBounds.intersects(objectBounds);
			const bool canHitObstacle = it->coin || it->boost || it->fuel || it->scorePowerup || player.invulnerability <= 0.f;

			if (touchedObject && canHitObstacle)
			{
				if (it->coin)
				{
					const int coinValue = 1 + CarCoinBonus(selectedCars[playerIndex]);
					player.coins += coinValue;
					walletCoins += coinValue;
					player.score += 10 * coinValue;
					SaveWallet();
					coinSound.play();
				}
				else if (it->boost)
				{
					player.boostTimer = selectedCars[playerIndex] == 4 ? 10.f : 7.f;
					player.score += 25;
					boostSound.play();
				}
				else if (it->fuel)
				{
					player.fuel = std::min(100.f, player.fuel + 45.f);
					player.score += 10;
					fuelSound.play();
				}
				else if (it->scorePowerup)
				{
					player.score += 500;
					coinSound.play();
				}
				else
				{
					HandleObstacleHit(player);
					hitSound.play();
				}
				objectCollectedOrHit = true;
				break;
			}
		}

		if (objectCollectedOrHit || it->y > static_cast<float>(window.getSize().y))
		{
			it = objects.erase(it);
		}
		else
		{
			++it;
		}
	}

	const float safeObjectGap = difficulty == Difficulty::Easy ? 850.f :
		(difficulty == Difficulty::Hard ? 500.f : std::max(MinimumObjectGap, 500.f * 1.7f * 0.8f));
	if (spawnClock.getElapsedTime().asSeconds() >= SpawnInterval() &&
		std::none_of(objects.begin(), objects.end(), [safeObjectGap](const GameObject& object)
		{
			return object.y < safeObjectGap;
		}))
	{
		SpawnObject();
		spawnClock.restart();
	}

	for (Player& player : players)
	{
		if (player.lives > 0)
		{
			player.score += player.boostTimer > 0.f ? 3 : 1;
			highScore = std::max(highScore, player.score);
		}
	}

	const bool gameFinished = gameMode == GameMode::Solo
		? players[0].lives <= 0
		: players[0].lives <= 0 && players[1].lives <= 0;
	if (gameFinished)
	{
		if (gameMode == GameMode::Solo || roundNumber >= MultiplayerRounds)
		{
			RecordScores();
		}
		if (gameMode == GameMode::Multiplayer)
		{
			roundWinner = players[0].score == players[1].score
				? -1 : (players[0].score > players[1].score ? 0 : 1);
			if (roundWinner >= 0)
			{
				++roundWins[roundWinner];
			}
			state = roundNumber < MultiplayerRounds ? State::RoundOver : State::GameOver;
		}
		else
		{
			state = State::GameOver;
		}
	}
}

void SFMLGame::UpdateAudio()
{
	if (state != State::Playing)
	{
		if (engineSound.getStatus() == sf::Sound::Playing)
		{
			engineSound.stop();
		}
		return;
	}

	if (engineSound.getStatus() != sf::Sound::Playing)
	{
		engineSound.play();
	}

	const float speed = ObjectSpeed(players[0].lane);
	engineSound.setPitch(std::clamp(speed / 500.f, 0.8f, 1.8f));
}

void SFMLGame::DrawGrass(float roadLeft, float roadWidth)
{
	const float windowWidth = static_cast<float>(window.getSize().x);
	const float windowHeight = static_cast<float>(window.getSize().y);
	sf::RectangleShape grass(sf::Vector2f(windowWidth, windowHeight));
	grass.setFillColor(sf::Color(46, 125, 45));
	window.draw(grass);

	const float bandHeight = 38.f;
	float y = -bandHeight + roadScrollOffset;
	int bandIndex = 0;
	while (y < windowHeight)
	{
		const sf::Color bandColor = bandIndex % 2 == 0
			? sf::Color(54, 139, 49) : sf::Color(42, 116, 42);
		sf::RectangleShape leftBand(sf::Vector2f(roadLeft, bandHeight));
		leftBand.setPosition(0.f, y);
		leftBand.setFillColor(bandColor);
		window.draw(leftBand);

		const float rightStart = roadLeft + roadWidth;
		sf::RectangleShape rightBand(sf::Vector2f(windowWidth - rightStart, bandHeight));
		rightBand.setPosition(rightStart, y);
		rightBand.setFillColor(bandColor);
		window.draw(rightBand);

		y += bandHeight * 2.f;
		++bandIndex;
	}

	const float tuftSpacing = 36.f;
	const float tuftOffset = std::fmod(roadScrollOffset, 54.f);
	for (float x = 8.f; x < windowWidth; x += tuftSpacing)
	{
		if (x > roadLeft - 12.f && x < roadLeft + roadWidth + 12.f)
		{
			continue;
		}

		for (float tuftY = -54.f + tuftOffset; tuftY < windowHeight; tuftY += 54.f)
		{
			sf::RectangleShape blade(sf::Vector2f(3.f, 13.f));
			blade.setPosition(x, tuftY);
			blade.setRotation((static_cast<int>(x + tuftY) % 2 == 0) ? -18.f : 18.f);
			blade.setFillColor(sf::Color(111, 177, 69, 220));
			window.draw(blade);
		}
	}
}

void SFMLGame::Draw()
{
	window.clear(sf::Color(18, 24, 38));
	window.setView(window.getDefaultView());

	const float roadLeft = RoadLeft();
	const float roadWidth = LaneWidth * ActiveLaneCount();
	DrawGrass(roadLeft, roadWidth);
	sf::RectangleShape road(sf::Vector2f(roadWidth, static_cast<float>(window.getSize().y)));
	road.setPosition(roadLeft, 0.f);
	road.setFillColor(sf::Color(55, 55, 65));
	window.draw(road);

	for (int lane = 1; lane < ActiveLaneCount(); ++lane)
	{
		sf::RectangleShape divider(sf::Vector2f(lane == SoloLaneCount && gameMode == GameMode::Multiplayer ? 10.f : 5.f,
			static_cast<float>(window.getSize().y)));
		divider.setPosition(roadLeft + LaneWidth * lane, 0.f);
		divider.setFillColor(lane == SoloLaneCount && gameMode == GameMode::Multiplayer
			? sf::Color(245, 190, 65) : sf::Color(220, 220, 220));
		window.draw(divider);
	}

	if ((state == State::Playing || state == State::Paused) && weather == Weather::Night)
	{
		sf::RectangleShape nightShade(sf::Vector2f(static_cast<float>(window.getSize().x),
			static_cast<float>(window.getSize().y)));
		nightShade.setFillColor(sf::Color(5, 10, 35, 115));
		window.draw(nightShade);
	}

	sf::Text text;
	text.setFont(font);
	text.setCharacterSize(23);
	text.setFillColor(sf::Color::White);

	if (state == State::Playing || state == State::Paused)
	{
		std::ostringstream firstPlayerStatus;
		if (gameMode == GameMode::Multiplayer)
		{
			firstPlayerStatus << "Raundas " << roundNumber << "/" << MultiplayerRounds << "  ";
		}
		firstPlayerStatus << "P1 Score: " << players[0].score << "  Lives: " << players[0].lives
			<< "  Boost x" << (players[0].boostTimer > 0.f ? "1.7" : "1.0")
			<< " (" << static_cast<int>(players[0].boostTimer) << "s)"
			<< (players[0].prankTimer > 0.f ? "  PRANK!" : "") << "  Wallet: " << walletCoins;
		text.setString(firstPlayerStatus.str());
		text.setPosition(20.f, 10.f);
		window.draw(text);

		const int playerCount = gameMode == GameMode::Multiplayer ? 2 : 1;
		for (int playerIndex = 0; playerIndex < playerCount; ++playerIndex)
		{
			const float meterX = playerIndex == 0 ? 20.f : 780.f;
			text.setCharacterSize(18);
			text.setString("Kuras");
			text.setPosition(meterX, 49.f);
			window.draw(text);

			sf::RectangleShape fuelBackground(sf::Vector2f(180.f, 17.f));
			fuelBackground.setPosition(meterX + 65.f, 53.f);
			fuelBackground.setFillColor(sf::Color(30, 35, 45));
			window.draw(fuelBackground);

			sf::RectangleShape fuelFill(sf::Vector2f(180.f * players[playerIndex].fuel / 100.f, 17.f));
			fuelFill.setPosition(meterX + 65.f, 53.f);
			fuelFill.setFillColor(players[playerIndex].fuel > 35.f ? sf::Color(70, 220, 110)
				: (players[playerIndex].fuel > 15.f ? sf::Color(245, 190, 55) : sf::Color(235, 65, 50)));
			window.draw(fuelFill);
		}

		text.setCharacterSize(18);
		text.setFillColor(weather == Weather::Rain ? sf::Color(165, 205, 255) :
			(weather == Weather::Night ? sf::Color(220, 205, 255) : sf::Color(210, 220, 225)));
		text.setPosition(20.f, 82.f);
		text.setString(DifficultyName() + " | " + WeatherName());
		window.draw(text);

		if (gameMode == GameMode::Multiplayer)
		{
			text.setCharacterSize(23);
			text.setFillColor(sf::Color::White);
			std::ostringstream secondPlayerStatus;
			secondPlayerStatus << "P2 Score: " << players[1].score << "  Lives: " << players[1].lives
				<< "  Boost x" << (players[1].boostTimer > 0.f ? "1.7" : "1.0")
				<< " (" << static_cast<int>(players[1].boostTimer) << "s)"
				<< (players[1].prankTimer > 0.f ? "  PRANK!" : "");
			text.setString(secondPlayerStatus.str());
			text.setPosition(780.f, 10.f);
			window.draw(text);
		}
	}

	for (const GameObject& object : objects)
	{
		const float objectCenterX = RoadLeft() + LaneWidth * (object.lanePosition + 0.5f);
		if (object.coin)
		{
			coinSprite.setPosition(objectCenterX - coinSprite.getGlobalBounds().width / 2.f, object.y);
			window.draw(coinSprite);
		}
		else if (object.boost)
		{
			DrawBoostIcon(objectCenterX, object.y + 32.f);
		}
		else if (object.fuel)
		{
			DrawFuelIcon(objectCenterX, object.y + 35.f);
		}
		else if (object.scorePowerup)
		{
			DrawScorePowerup(objectCenterX, object.y + 34.f);
		}
		else
		{
			obstacleSprite.setTexture(obstacleTextures[object.textureIndex]);
			const sf::Vector2f obstacleSize = ObstacleSize(object.textureIndex);
			const sf::FloatRect bounds = obstacleSprite.getLocalBounds();
			obstacleSprite.setScale(obstacleSize.x / bounds.width, obstacleSize.y / bounds.height);
			obstacleSprite.setPosition(objectCenterX - obstacleSprite.getGlobalBounds().width / 2.f, object.y);
			window.draw(obstacleSprite);
			if (object.turnSignalStarted && object.targetLane >= 0 &&
				(object.turnSignalTimer > 0.f || object.laneChangeTimer > 0.f) &&
				static_cast<int>(gameElapsedSeconds * 8.f) % 2 == 0)
			{
				const float direction = object.targetLane > object.lanePosition ? 1.f : -1.f;
				sf::CircleShape signal(9.f);
				signal.setFillColor(sf::Color(255, 190, 35));
				signal.setPosition(objectCenterX + direction * 52.f - 9.f, object.y + obstacleSize.y * 0.55f);
				window.draw(signal);
			}
		}
	}

	const int playerCount = gameMode == GameMode::Multiplayer ? 2 : 1;
	for (int playerIndex = 0; playerIndex < playerCount; ++playerIndex)
	{
		const Player& player = players[playerIndex];
		if (player.lives <= 0 || (player.blinkTimer > 0.f && static_cast<int>(player.blinkTimer * 12.f) % 2 == 0))
		{
			continue;
		}

		carSprite.setTexture(carTextures[selectedCars[playerIndex]]);
		const sf::FloatRect carBounds = carSprite.getLocalBounds();
		const float carScale = std::min(145.f / carBounds.width, 225.f / carBounds.height);
		carSprite.setScale(carScale, carScale);
		const float carY = PlayerCarY() - (player.boostTimer > 0.f ? 28.f : 0.f);
		carSprite.setPosition(LaneCenter(GetPlayerLane(playerIndex)) - carSprite.getGlobalBounds().width / 2.f, carY);
		carSprite.setColor(sf::Color::White);
		window.draw(carSprite);
		if (player.boostTimer > 0.f)
		{
			sf::CircleShape boostGlow(42.f);
			boostGlow.setOrigin(42.f, 42.f);
			boostGlow.setPosition(carSprite.getPosition().x + carSprite.getGlobalBounds().width * 0.5f,
					carY + 105.f);
			boostGlow.setFillColor(sf::Color::Transparent);
			boostGlow.setOutlineThickness(5.f);
			boostGlow.setOutlineColor(sf::Color(50, 210, 255, 190));
			window.draw(boostGlow);
		}
	}

	if (state == State::Playing || state == State::Paused)
	{
		DrawWeatherOverlay();
	}

	const float windowHeight = static_cast<float>(window.getSize().y);
	sf::View interfaceView(sf::FloatRect(0.f, 0.f, 1400.f, 850.f));
	interfaceView.setViewport(sf::FloatRect(0.f, (windowHeight - 850.f) / (2.f * windowHeight),
		1.f, 850.f / windowHeight));
	window.setView(interfaceView);

	if (state == State::Menu)
	{
		sf::RectangleShape panel(sf::Vector2f(1080.f, 730.f));
		panel.setPosition(160.f, 60.f);
		panel.setFillColor(sf::Color(11, 19, 34, 245));
		panel.setOutlineThickness(3.f);
		panel.setOutlineColor(sf::Color(75, 173, 205));
		window.draw(panel);

		sf::RectangleShape accent(sf::Vector2f(1080.f, 9.f));
		accent.setPosition(160.f, 60.f);
		accent.setFillColor(sf::Color(50, 205, 190));
		window.draw(accent);

		text.setCharacterSize(52);
		text.setPosition(515.f, 92.f);
		text.setFillColor(sf::Color(255, 220, 115));
		text.setString("RACING GAME");
		window.draw(text);
		text.setCharacterSize(21);
		text.setFillColor(sf::Color(190, 210, 230));
		text.setPosition(495.f, 160.f);
		text.setString("PASIRUOSK IR STARTUOK");
		window.draw(text);

		text.setCharacterSize(23);
		text.setFillColor(sf::Color::White);
		text.setPosition(390.f, 213.f);
		text.setString("1 - SOLO   2 - 2 ZAIDEJAI   REZIMAS: " +
			std::string(gameMode == GameMode::Solo ? "SOLO" : "MULTIPLAYER") +
			"     SUNKUMAS: " + DifficultyName());
		window.draw(text);

		sf::RectangleShape firstCard(sf::Vector2f(455.f, 292.f));
		firstCard.setPosition(225.f, 275.f);
		firstCard.setFillColor(sf::Color(25, 38, 57));
		firstCard.setOutlineThickness(2.f);
		firstCard.setOutlineColor(sf::Color(62, 150, 178));
		window.draw(firstCard);
		text.setCharacterSize(23);
		text.setFillColor(sf::Color(100, 220, 205));
		text.setPosition(255.f, 292.f);
		text.setString("ZAIDEJAS 1  |  A / D KEISTI MASINA");
		window.draw(text);
		text.setCharacterSize(19);
		text.setFillColor(sf::Color::White);
		text.setPosition(270.f, 332.f);
		text.setString("Masina " + std::to_string(selectedCars[0] + 1) + " / 5 - " +
			(ownedCars[selectedCars[0]] ? "atrakinta" : "uzrakinta shop'e") + " | " + CarAbility(selectedCars[0]));
		window.draw(text);
		carSprite.setTexture(carTextures[selectedCars[0]]);
		sf::FloatRect previewBounds = carSprite.getLocalBounds();
		float previewScale = std::min(110.f / previewBounds.width, 170.f / previewBounds.height);
		carSprite.setScale(previewScale, previewScale);
		carSprite.setPosition(400.f, 375.f);
		carSprite.setColor(sf::Color::White);
		window.draw(carSprite);

		sf::RectangleShape secondCard(sf::Vector2f(455.f, 292.f));
		secondCard.setPosition(720.f, 275.f);
		secondCard.setFillColor(sf::Color(25, 38, 57));
		secondCard.setOutlineThickness(2.f);
		secondCard.setOutlineColor(gameMode == GameMode::Multiplayer
			? sf::Color(62, 150, 178) : sf::Color(75, 85, 100));
		window.draw(secondCard);
		text.setCharacterSize(23);
		text.setFillColor(sf::Color(100, 220, 205));
		text.setPosition(750.f, 292.f);
		text.setString("ZAIDEJAS 2  |  RODYKLES KEISTI MASINA");
		window.draw(text);
		text.setCharacterSize(19);
		text.setFillColor(sf::Color::White);
		text.setPosition(765.f, 332.f);
		text.setString(gameMode == GameMode::Multiplayer
			? "Masina " + std::to_string(selectedCars[1] + 1) + " / 5 - " +
				(ownedCars[selectedCars[1]] ? "atrakinta" : "uzrakinta shop'e") + " | " + CarAbility(selectedCars[1])
			: "Pasirink 2 zaideju rezima su klavisu 2");
		window.draw(text);
		if (gameMode == GameMode::Multiplayer)
		{
			carSprite.setTexture(carTextures[selectedCars[1]]);
			previewBounds = carSprite.getLocalBounds();
			previewScale = std::min(110.f / previewBounds.width, 170.f / previewBounds.height);
			carSprite.setScale(previewScale, previewScale);
			carSprite.setPosition(895.f, 375.f);
			window.draw(carSprite);
		}

		text.setCharacterSize(20);
		text.setFillColor(sf::Color(255, 220, 115));
		text.setPosition(330.f, 590.f);
		text.setString("COINS: " + std::to_string(walletCoins) + "     REKORDAS: " + std::to_string(highScore));
		window.draw(text);
		text.setFillColor(sf::Color::White);
		text.setPosition(265.f, 630.f);
		text.setString("ENTER - ZAISTI   S - SHOP   L - REKORDAI   R - RESET   E/M/H - EASY/MEDIUM/HARD");
		window.draw(text);
		text.setCharacterSize(17);
		text.setFillColor(sf::Color(190, 210, 230));
		text.setPosition(270.f, 680.f);
		text.setString("Kuras mazeja - rink degalu (F). Lietus ir naktis keiciasi zaidimo metu.");
		window.draw(text);
	}
	else if (state == State::Shop)
	{
		sf::RectangleShape panel(sf::Vector2f(1240.f, 710.f));
		panel.setPosition(80.f, 70.f);
		panel.setFillColor(sf::Color(11, 19, 34, 248));
		panel.setOutlineThickness(3.f);
		panel.setOutlineColor(sf::Color(75, 173, 205));
		window.draw(panel);

		text.setCharacterSize(43);
		text.setFillColor(sf::Color(255, 220, 115));
		text.setPosition(545.f, 95.f);
		text.setString("MASINU SHOP");
		window.draw(text);
		text.setCharacterSize(23);
		text.setFillColor(sf::Color::White);
		text.setPosition(465.f, 157.f);
		text.setString("Coins: " + std::to_string(walletCoins) + "    |    Perkamas zaidejas: P" +
			std::to_string(shopPlayer + 1));
		window.draw(text);
		text.setCharacterSize(18);
		text.setFillColor(sf::Color(190, 210, 230));
		text.setPosition(315.f, 205.f);
		text.setString("A/D arba rodykles - masina     B - pirkti     ENTER - pasirinkti     TAB - zaidejas");
		window.draw(text);

		for (std::size_t car = 0; car < carTextures.size(); ++car)
		{
			const float cardX = 130.f + static_cast<float>(car) * 225.f;
			sf::RectangleShape carCard(sf::Vector2f(205.f, 340.f));
			carCard.setPosition(cardX, 255.f);
			carCard.setFillColor(car == shopCar ? sf::Color(43, 62, 83) : sf::Color(25, 38, 57));
			carCard.setOutlineThickness(car == shopCar ? 4.f : 2.f);
			carCard.setOutlineColor(car == shopCar ? sf::Color(255, 205, 80) : sf::Color(62, 110, 140));
			window.draw(carCard);

			text.setCharacterSize(21);
			text.setFillColor(sf::Color::White);
			text.setPosition(cardX + 56.f, 272.f);
			text.setString("MASINA " + std::to_string(car + 1));
			window.draw(text);

			carSprite.setTexture(carTextures[car]);
			const sf::FloatRect carBounds = carSprite.getLocalBounds();
			const float carScale = std::min(90.f / carBounds.width, 150.f / carBounds.height);
			carSprite.setScale(carScale, carScale);
			carSprite.setPosition(cardX + 57.f, 315.f);
			carSprite.setColor(sf::Color::White);
			window.draw(carSprite);

			text.setCharacterSize(20);
			text.setFillColor(sf::Color(255, 220, 115));
			text.setPosition(cardX + 30.f, 482.f);
			text.setString(CarPrice(car) == 0 ? "NEMOKAMA" : std::to_string(CarPrice(car)) + " COINS");
			window.draw(text);
			text.setCharacterSize(17);
			text.setFillColor(ownedCars[car] ? sf::Color(100, 220, 125) : sf::Color(230, 170, 125));
			text.setPosition(cardX + 25.f, 524.f);
			text.setString(ownedCars[car] ? "ATRakinta" : "Uzsakinta");
			window.draw(text);
			text.setCharacterSize(15);
			text.setFillColor(sf::Color(170, 220, 245));
			text.setPosition(cardX + 15.f, 550.f);
			text.setString(CarAbility(car));
			window.draw(text);
			if (car == shopCar)
			{
				text.setCharacterSize(17);
				text.setFillColor(sf::Color(255, 220, 115));
				text.setPosition(cardX + 29.f, 575.f);
				text.setString("PASIRINKTA");
				window.draw(text);
			}
		}

		text.setCharacterSize(20);
		text.setFillColor(sf::Color::White);
		text.setPosition(275.f, 630.f);
		text.setString(ownedCars[shopCar] ? "ENTER - pasirinkti masina zaidejui" : "B - pirkti pasirinkta masina");
		window.draw(text);
		text.setPosition(565.f, 680.f);
		text.setString("ESC - grizti i meniu");
		window.draw(text);
	}
	else if (state == State::Leaderboard)
	{
		sf::RectangleShape panel(sf::Vector2f(780.f, 650.f));
		panel.setPosition(310.f, 95.f);
		panel.setFillColor(sf::Color(11, 19, 34, 248));
		panel.setOutlineThickness(3.f);
		panel.setOutlineColor(sf::Color(75, 173, 205));
		window.draw(panel);

		text.setCharacterSize(42);
		text.setFillColor(sf::Color(255, 220, 115));
		text.setPosition(510.f, 135.f);
		text.setString("REKORDU SIENA");
		window.draw(text);
		text.setCharacterSize(24);
		text.setFillColor(sf::Color::White);
		if (records.empty())
		{
			text.setPosition(495.f, 300.f);
			text.setString("Kol kas rezultatu nera");
			window.draw(text);
		}
		else
		{
			for (std::size_t index = 0; index < records.size(); ++index)
			{
				const float rowY = 220.f + static_cast<float>(index) * 42.f;
				text.setPosition(390.f, rowY);
				text.setString(std::to_string(index + 1) + ".   " + std::to_string(records[index].score) + " tasku");
				window.draw(text);

				text.setCharacterSize(18);
				text.setFillColor(sf::Color(185, 210, 230));
				text.setPosition(655.f, rowY + 4.f);
				text.setString(FormatRecordTime(records[index].achievedAt));
				window.draw(text);
				text.setCharacterSize(24);
				text.setFillColor(sf::Color::White);
			}
		}
		text.setCharacterSize(20);
		text.setPosition(550.f, 690.f);
		text.setString("ESC - grizti");
		window.draw(text);
	}
	else if (state == State::ResetConfirm)
	{
		sf::RectangleShape panel(sf::Vector2f(650.f, 230.f));
		panel.setPosition(375.f, 300.f);
		panel.setFillColor(sf::Color(10, 10, 20, 240));
		window.draw(panel);
		text.setPosition(435.f, 350.f);
		text.setString("Resetinti visus " + std::to_string(walletCoins) + " coins?");
		window.draw(text);
		text.setPosition(510.f, 420.f);
		text.setString("ENTER - taip | ESC - atsaukti");
		window.draw(text);
	}
	else if (state == State::Paused)
	{
		sf::RectangleShape panel(sf::Vector2f(420.f, 150.f));
		panel.setPosition((window.getSize().x - 420.f) * 0.5f, 340.f);
		panel.setFillColor(sf::Color(10, 10, 20, 230));
		window.draw(panel);
		text.setCharacterSize(46);
		text.setPosition(window.getSize().x * 0.5f - 85.f, 380.f);
		text.setString("PAUZE - P");
		window.draw(text);
	}
	else if (state == State::RoundOver)
	{
		sf::RectangleShape panel(sf::Vector2f(760.f, 390.f));
		panel.setPosition(320.f, 220.f);
		panel.setFillColor(sf::Color(10, 10, 20, 240));
		window.draw(panel);

		text.setCharacterSize(40);
		text.setPosition(470.f, 255.f);
		text.setString("RAUNDAS " + std::to_string(roundNumber) + " BAIGTAS");
		window.draw(text);

		text.setCharacterSize(28);
		text.setPosition(495.f, 330.f);
		text.setString(roundWinner < 0 ? "Raundas lygus!" : "Raunda laimejo P" + std::to_string(roundWinner + 1));
		window.draw(text);

		text.setCharacterSize(24);
		text.setPosition(480.f, 390.f);
		text.setString("Serijos pergales: P1 " + std::to_string(roundWins[0]) +
			" - P2 " + std::to_string(roundWins[1]));
		window.draw(text);

		text.setPosition(470.f, 470.f);
		text.setString("ENTER - kitas raundas");
		window.draw(text);
	}
	else if (state == State::GameOver)
	{
		sf::RectangleShape panel(sf::Vector2f(760.f, 390.f));
		panel.setPosition(320.f, 220.f);
		panel.setFillColor(sf::Color(10, 10, 20, 240));
		window.draw(panel);

		text.setCharacterSize(42);
		text.setPosition(465.f, 255.f);
		text.setString("ZAIDIMAS BAIGTAS");
		window.draw(text);

		text.setCharacterSize(28);
		if (gameMode == GameMode::Multiplayer)
		{
			const std::string result = roundWins[0] == roundWins[1]
				? "Serija baigesi lygiosiomis!"
				: (roundWins[0] > roundWins[1] ? "Serija laimejo P1!" : "Serija laimejo P2!");
			text.setPosition(470.f, 335.f);
			text.setString(result);
			window.draw(text);

			text.setCharacterSize(24);
			text.setPosition(440.f, 400.f);
			text.setString("Raundai: P1 " + std::to_string(roundWins[0]) +
				" - P2 " + std::to_string(roundWins[1]));
			window.draw(text);
		}
		else
		{
			text.setPosition(530.f, 370.f);
			text.setString("Tavo rezultatas: " + std::to_string(players[0].score));
			window.draw(text);
		}

		text.setCharacterSize(23);
		text.setPosition(465.f, 485.f);
		text.setString("ENTER - zaisti dar karta   |   ESC - meniu");
		window.draw(text);
	}

	window.display();
}
