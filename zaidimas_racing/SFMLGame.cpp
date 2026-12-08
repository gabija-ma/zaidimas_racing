#define NOMINMAX
#include <Windows.h>

#include "SFMLGame.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>

void SFMLGame::Run()
{
	window.create(sf::VideoMode(1400, 850), "Racing Game", sf::Style::Close);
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
		!hitSoundBuffer.loadFromFile((assetDirectory / "hit.wav").string()))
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

	for (std::size_t index = 1; ; ++index)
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
	std::ifstream input(saveFile.parent_path() / "highscore.txt");
	if (input)
	{
		input >> highScore;
		if (!input || highScore < 0)
		{
			highScore = 0;
		}
	}
}

void SFMLGame::SaveHighScore()
{
	std::ofstream output(saveFile.parent_path() / "highscore.txt", std::ios::trunc);
	if (output)
	{
		output << highScore;
	}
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

	const int price = static_cast<int>(shopCar) * 10;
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
	roundWins = {};
	roundNumber = 1;
	roundWinner = -1;
	gameOverPlayer = -1;
	lastSpawnedLanes = { -1, -1 };
	gameElapsedSeconds = 0.f;
	objects.clear();
	clock.restart();
	spawnClock.restart();
}

void SFMLGame::StartNextRound()
{
	players = {};
	players[0].lane = 1;
	players[1].lane = 4;
	lastSpawnedLanes = { -1, -1 };
	gameElapsedSeconds = 0.f;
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
			else if (state == State::Shop || state == State::ResetConfirm)
			{
				state = State::Menu;
			}
			else if (state == State::RoundOver)
			{
				state = State::GameOver;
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
			else if (event.key.code == sf::Keyboard::S)
			{
				state = State::Shop;
				shopPlayer = 0;
				shopCar = selectedCars[0];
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

float SFMLGame::ObjectSpeed(int lane) const
{
	const int speedLevel = static_cast<int>(gameElapsedSeconds / 5.f);
	const float baseSpeed = std::min(1200.f, 500.f + speedLevel * 80.f);
	const int playerIndex = gameMode == GameMode::Multiplayer && lane >= SoloLaneCount ? 1 : 0;
	return players[playerIndex].boostTimer > 0.f ? baseSpeed * 1.7f : baseSpeed;
}

float SFMLGame::SpawnInterval() const
{
	const int speedLevel = static_cast<int>(gameElapsedSeconds / 5.f);
	return std::min(1.0f, 0.65f + speedLevel * 0.06f);
}

void SFMLGame::SpawnObject()
{
	std::uniform_int_distribution<int> kind(0, 9);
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
		const int objectKind = kind(random);
		object.coin = objectKind <= 3;
		object.boost = objectKind >= 4 && objectKind <= 6;
		if (!object.coin && !object.boost)
		{
			object.textureIndex = obstacle(random);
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

void SFMLGame::Update()
{
	if (state != State::Playing)
	{
		return;
	}

	const float elapsed = std::min(clock.restart().asSeconds(), 0.1f);
	gameElapsedSeconds += elapsed;
	roadScrollOffset = std::fmod(roadScrollOffset + 520.f * elapsed, 80.f);
	for (Player& player : players)
	{
		player.stunTimer = std::max(0.f, player.stunTimer - elapsed);
		player.blinkTimer = std::max(0.f, player.blinkTimer - elapsed);
		player.invulnerability = std::max(0.f, player.invulnerability - elapsed);
		player.boostTimer = std::max(0.f, player.boostTimer - elapsed);
		player.prankTimer = std::max(0.f, player.prankTimer - elapsed);
	}

	for (GameObject& object : objects)
	{
		object.previousY = object.y;
		object.y += ObjectSpeed(object.lane) * elapsed;
	}

	for (auto it = objects.begin(); it != objects.end();)
	{
		bool objectCollectedOrHit = false;
		for (int playerIndex = 0; playerIndex < (gameMode == GameMode::Multiplayer ? 2 : 1); ++playerIndex)
		{
			Player& player = players[playerIndex];
			if (player.lives <= 0 || player.lane != it->lane)
			{
				continue;
			}

			const sf::Vector2u carTextureSize = carTextures[selectedCars[playerIndex]].getSize();
			const float carScale = std::min(145.f / carTextureSize.x, 225.f / carTextureSize.y);
			const float carWidth = carTextureSize.x * carScale;
			const float carHeight = carTextureSize.y * carScale;
			const sf::FloatRect carBounds(
				LaneCenter(player.lane) - carWidth * 0.5f,
				PlayerCarY - (player.boostTimer > 0.f ? 28.f : 0.f),
				carWidth,
				carHeight);

			float objectWidth = 0.f;
			float objectHeight = 0.f;
			if (it->coin)
			{
				objectWidth = coinSprite.getGlobalBounds().width;
				objectHeight = coinSprite.getGlobalBounds().height;
			}
			else if (it->boost)
			{
				objectWidth = 64.f;
				objectHeight = 64.f;
			}
			else
			{
				objectWidth = ObstacleWidth;
				objectHeight = ObstacleHeight;
			}

			const float sweptTop = std::min(it->previousY, it->y);
			const float sweptBottom = std::max(it->previousY, it->y) + objectHeight;
			const sf::FloatRect objectBounds(
				LaneCenter(it->lane) - objectWidth * 0.5f,
				sweptTop,
				objectWidth,
				sweptBottom - sweptTop);
			const bool touchedObject = carBounds.intersects(objectBounds);
			const bool canHitObstacle = it->coin || it->boost || player.invulnerability <= 0.f;

			if (touchedObject && canHitObstacle)
			{
				if (it->coin)
				{
					++player.coins;
					++walletCoins;
					player.score += 10;
					SaveWallet();
					coinSound.play();
				}
				else if (it->boost)
				{
					player.boostTimer = 7.f;
					player.score += 25;
					boostSound.play();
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

		if (objectCollectedOrHit || it->y > 850.f)
		{
			it = objects.erase(it);
		}
		else
		{
			++it;
		}
	}

	const float safeObjectGap = std::max(MinimumObjectGap, 500.f * 1.7f * 0.8f);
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
		SaveHighScore();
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

		if (gameMode == GameMode::Multiplayer)
		{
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
		if (object.coin)
		{
			coinSprite.setPosition(LaneCenter(object.lane) - coinSprite.getGlobalBounds().width / 2.f, object.y);
			window.draw(coinSprite);
		}
		else if (object.boost)
		{
			DrawBoostIcon(LaneCenter(object.lane), object.y + 32.f);
		}
		else
		{
			obstacleSprite.setTexture(obstacleTextures[object.textureIndex]);
			const sf::FloatRect bounds = obstacleSprite.getLocalBounds();
			obstacleSprite.setScale(ObstacleWidth / bounds.width, ObstacleHeight / bounds.height);
			obstacleSprite.setPosition(LaneCenter(object.lane) - obstacleSprite.getGlobalBounds().width / 2.f, object.y);
			window.draw(obstacleSprite);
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
		const float carY = PlayerCarY - (player.boostTimer > 0.f ? 28.f : 0.f);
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

	if (state == State::Menu)
	{
		sf::RectangleShape panel(sf::Vector2f(920.f, 610.f));
		panel.setPosition(240.f, 115.f);
		panel.setFillColor(sf::Color(10, 10, 20, 235));
		window.draw(panel);

		text.setCharacterSize(46);
		text.setPosition(520.f, 155.f);
		text.setString("RACING GAME");
		window.draw(text);

		text.setCharacterSize(24);
		text.setPosition(410.f, 235.f);
		text.setString("1 - vienas zaidejas     2 - du zaidejai");
		window.draw(text);

		text.setPosition(410.f, 280.f);
		text.setString("Pasirinktas rezimas: " + std::string(gameMode == GameMode::Solo ? "SOLO" : "MULTIPLAYER"));
		window.draw(text);

		text.setCharacterSize(22);
		text.setPosition(390.f, 340.f);
		text.setString("P1 pasirinkimas (A/D): masina " + std::to_string(selectedCars[0] + 1) +
			" / " + std::to_string(carTextures.size()) +
			(ownedCars[selectedCars[0]] ? " (atrakinta)" : " (uzrakinta - shop)"));
		window.draw(text);

		carSprite.setTexture(carTextures[selectedCars[0]]);
		sf::FloatRect previewBounds = carSprite.getLocalBounds();
		float previewScale = std::min(100.f / previewBounds.width, 150.f / previewBounds.height);
		carSprite.setScale(previewScale, previewScale);
		carSprite.setPosition(520.f, 385.f);
		carSprite.setColor(sf::Color::White);
		window.draw(carSprite);

		if (gameMode == GameMode::Multiplayer)
		{
			text.setPosition(760.f, 340.f);
			text.setString("P2 pasirinkimas (rodykles): masina " + std::to_string(selectedCars[1] + 1) +
				" / " + std::to_string(carTextures.size()) +
				(ownedCars[selectedCars[1]] ? " (atrakinta)" : " (uzrakinta - shop)"));
			window.draw(text);

			carSprite.setTexture(carTextures[selectedCars[1]]);
			previewBounds = carSprite.getLocalBounds();
			previewScale = std::min(100.f / previewBounds.width, 150.f / previewBounds.height);
			carSprite.setScale(previewScale, previewScale);
			carSprite.setPosition(930.f, 385.f);
			window.draw(carSprite);
		}

		text.setCharacterSize(22);
		text.setPosition(490.f, 580.f);
		text.setString("Coins: " + std::to_string(walletCoins) + "   S - shop   R - reset coins\nP1: A/D   |   P2: rodykles   |   ENTER - pradeti\nBoostas 7s pagreitina kliutis x1.7 ir score; Q/Right Shift - prank");
		window.draw(text);
	}
	else if (state == State::Shop)
	{
		sf::RectangleShape panel(sf::Vector2f(760.f, 500.f));
		panel.setPosition(320.f, 175.f);
		panel.setFillColor(sf::Color(10, 10, 20, 240));
		window.draw(panel);

		const int price = static_cast<int>(shopCar) * 10;
		text.setCharacterSize(38);
		text.setPosition(550.f, 215.f);
		text.setString("MASINU SHOP");
		window.draw(text);

		text.setCharacterSize(25);
		text.setPosition(425.f, 290.f);
		text.setString("Balansas: " + std::to_string(walletCoins) + " coins");
		window.draw(text);
		text.setPosition(425.f, 345.f);
		text.setString("Zaidejas " + std::to_string(shopPlayer + 1) + " | Masina " +
			std::to_string(shopCar + 1) + " | Kaina: " + std::to_string(price));
		window.draw(text);
		text.setPosition(425.f, 395.f);
		text.setString(ownedCars[shopCar] ? "Atrakinta - ENTER pasirinkti" : "B - pirkti masina");
		window.draw(text);

		carSprite.setTexture(carTextures[shopCar]);
		const sf::FloatRect shopCarBounds = carSprite.getLocalBounds();
		const float shopCarScale = std::min(95.f / shopCarBounds.width, 145.f / shopCarBounds.height);
		carSprite.setScale(shopCarScale, shopCarScale);
		carSprite.setPosition(650.f, 390.f);
		carSprite.setColor(sf::Color::White);
		window.draw(carSprite);

		text.setPosition(385.f, 510.f);
		text.setString("A/D arba rodykles - masina | TAB - pirkejas | B - pirkti");
		window.draw(text);
		text.setPosition(540.f, 565.f);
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
