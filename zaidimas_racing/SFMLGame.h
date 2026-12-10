#pragma once

#include <SFML/Audio.hpp>
#include <SFML/Graphics.hpp>
#include <array>
#include <filesystem>
#include <random>
#include <string>
#include <vector>

class SFMLGame
{
public:
	void Run();

private:
	struct GameObject
	{
		int lane = 1;
		float y = -100.f;
		float previousY = -100.f;
		bool coin = false;
		bool boost = false;
		bool fuel = false;
		bool scorePowerup = false;
		std::size_t textureIndex = 0;
		float lanePosition = 0.f;
		float previousLanePosition = 0.f;
		int targetLane = -1;
		bool turnSignalStarted = false;
		float turnSignalTimer = 0.f;
		float laneChangeTimer = 0.f;
	};

	enum class State
	{
		Menu,
		Playing,
		Paused,
		Shop,
		Leaderboard,
		ResetConfirm,
		RoundOver,
		GameOver
	};

	static constexpr int SoloLaneCount = 3;
	static constexpr int MultiplayerLaneCount = 6;
	static constexpr float LaneWidth = 200.f;
	static constexpr float ObstacleWidth = 150.f;
	static constexpr float MinimumObstacleHeight = 260.f;
	static constexpr float MaximumObstacleHeight = 300.f;
	static constexpr float MinimumObjectGap = 260.f;
	static constexpr int StartLives = 3;
	static constexpr int MultiplayerRounds = 3;
	static constexpr int PrankCost = 5;
	static constexpr int LaneChangeCost = 1;

	struct Player
	{
		int lane = 1;
		int lives = StartLives;
		int score = 0;
		int coins = 0;
		float stunTimer = 0.f;
		float blinkTimer = 0.f;
		float invulnerability = 0.f;
		float boostTimer = 0.f;
		float prankTimer = 0.f;
		float fuel = 100.f;
	};

	enum class GameMode
	{
		Solo,
		Multiplayer
	};

	enum class Difficulty
	{
		Easy,
		Medium,
		Hard
	};

	enum class Weather
	{
		Clear,
		Rain,
		Night
	};

	sf::RenderWindow window;
	sf::Font font;
	std::filesystem::path assetDirectory;
	std::filesystem::path saveFile;
	std::vector<sf::Texture> carTextures;
	std::vector<sf::Texture> obstacleTextures;
	sf::Texture coinTexture;
	sf::Sprite carSprite;
	sf::Sprite obstacleSprite;
	sf::Sprite coinSprite;
	sf::SoundBuffer engineBuffer;
	sf::SoundBuffer coinSoundBuffer;
	sf::SoundBuffer boostSoundBuffer;
	sf::SoundBuffer hitSoundBuffer;
	sf::SoundBuffer fuelSoundBuffer;
	sf::Sound engineSound;
	sf::Sound coinSound;
	sf::Sound boostSound;
	sf::Sound hitSound;
	sf::Sound fuelSound;

	State state = State::Menu;
	GameMode gameMode = GameMode::Solo;
	Difficulty difficulty = Difficulty::Medium;
	Weather weather = Weather::Clear;
	std::mt19937 random;
	std::vector<GameObject> objects;
	sf::Clock clock;
	sf::Clock spawnClock;

	std::array<Player, 2> players{};
	std::array<std::size_t, 2> selectedCars{};
	std::array<int, 2> roundWins{};
	std::array<int, 2> lastSpawnedLanes{ -1, -1 };
	std::array<float, 2> lastFuelSpawnTimes{};
	std::vector<bool> ownedCars;
	std::vector<int> records;
	int highScore = 0;
	int walletCoins = 0;
	int roundNumber = 1;
	int roundWinner = -1;
	int gameOverPlayer = -1;
	std::size_t shopPlayer = 0;
	std::size_t shopCar = 0;
	float gameElapsedSeconds = 0.f;
	float roadScrollOffset = 0.f;
	float weatherChangeTimer = 18.f;

	void LoadResources();
	void StartGame();
	void ProcessEvents();
	void Update();
	void Draw();
	void UpdateAudio();
	void DrawGrass(float roadLeft, float roadWidth);
	void SpawnObject();
	void UpdateWeather(float elapsed);
	void DrawWeatherOverlay();
	void InitializePlayerLives();
	void HandleObstacleHit(Player& player);
	int ActiveLaneCount() const;
	int GetPlayerLane(int playerIndex) const;
	float RoadLeft() const;
	float LaneCenter(int lane) const;
	float PlayerCarY() const;
	sf::Vector2f ObstacleSize(std::size_t textureIndex) const;
	float CarFuelMultiplier(std::size_t car) const;
	int CarExtraLives(std::size_t car) const;
	int CarCoinBonus(std::size_t car) const;
	float DifficultySpeedMultiplier() const;
	float ObjectSpeed(int lane) const;
	float SpawnInterval() const;
	float CurrentLanePosition(const GameObject& object) const;
	std::string CarAbility(std::size_t car) const;
	std::string DifficultyName() const;
	std::string WeatherName() const;
	void LoadHighScore();
	void SaveHighScore();
	void RecordScores();
	int CarPrice(std::size_t car) const;
	void LoadWallet();
	void SaveWallet() const;
	bool SpendCoins(int amount);
	void BuySelectedCar();
	void StartNextRound();
	void UsePrank(int playerIndex);
	void SelectOwnedCar(int playerIndex, int direction);
	void DrawBoostIcon(float x, float y);
	void DrawFuelIcon(float x, float y);
	void DrawScorePowerup(float x, float y);
};
