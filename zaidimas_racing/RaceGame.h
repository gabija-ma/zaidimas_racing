
#pragma once // apsaugo nuo pakartotinio failo itraukimo

#include <chrono>
#include <random>
#include <string>
#include <vector>

// Vienas objektas kelyje: kliutis arba moneta
struct Object
{
	int lane = 1;        // juosta (0-2)
	int row = 0;         // eilute (0 - virsus)
	bool isCoin = false; // true - moneta, false - kliutis
};

// Visa zaidimo logika
class RaceGame
{
public:
	void Run(); // vienintele is isores kvieciama funkcija

private:
	// Nekintami nustatymai
	static constexpr int LaneCount = 3;
	static constexpr int BoardRows = 14;
	static constexpr int StartLives = 3;

	// Zaidimo busena
	bool running = true;   // ar programa veikia
	bool paused = false;
	bool gameOver = false;
	int playerLane = 1;
	int lives = StartLives;
	int score = 0;
	int coins = 0;
	int highScore = 0;
	int invulnerabilityFrames = 0; // kiek zingsniu dar nepazeidziamas

	// Laikmaciai
	std::chrono::milliseconds elapsedMove{ 0 };  // nuo paskutinio judejimo
	std::chrono::milliseconds elapsedSpawn{ 0 }; // nuo paskutinio naujo objekto

	std::vector<Object> objects; // objektai kelyje
	std::mt19937 random;         // atsitiktiniu skaiciu generatorius

	void ShowMenu();   // meniu
	void StartGame();  // pagrindinis zaidimo ciklas
	void Update(char key, std::chrono::milliseconds frameTime); // klavisu apdorojimas
	void Draw();       // piesimas
	void SpawnObject();    // naujas objektas
	void LoadHighScore();  // rekordo nuskaitymas
	void SaveHighScore();  // rekordo irasymas
	int CurrentSpeed() const; // laikas tarp judejimu (ms)
	std::chrono::milliseconds SpawnInterval() const; // laikas tarp nauju objektu
	void MovePlayer(int direction); // -1 kairen, 1 desinen
	bool ReadKey(char& key);        // klaviso nuskaitymas (nenaudojama)
	void SetCursorVisible(bool visible); // zymeklio rodymas
};
