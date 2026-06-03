// ============================================================
// SPACE SHOOTER - WORKING EXPLOSION VERSION (WITH GAME OVER LOGIC)
// OpenGL + GLFW + GLAD + stb_image
// ============================================================

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <iostream>
#include <vector>
#include <algorithm>
#include <ctime>
#include <cmath>

// ============================================================
// WINDOW
// ============================================================

const unsigned int WIDTH = 1280;
const unsigned int HEIGHT = 720;

// ============================================================
// SHADERS
// ============================================================

const char* vertexShaderSource = R"(
#version 330 core

layout (location = 0) in vec2 aPos;
layout (location = 1) in vec2 aTexCoord;

out vec2 TexCoord;

void main()
{
    gl_Position = vec4(aPos, 0.0, 1.0);
    TexCoord = aTexCoord;
}
)";

const char* fragmentShaderSource = R"(
#version 330 core

out vec4 FragColor;

in vec2 TexCoord;

uniform sampler2D texture1;
uniform vec4 overrideColor; // تم إضافة هذا للتحكم بلون الشاشة عند الخسارة

void main()
{
    vec4 color = texture(texture1, TexCoord);

    // remove black background
    if(color.r < 0.08 && color.g < 0.08 && color.b < 0.08)
    {
        discard;
    }

    FragColor = color * overrideColor;
}
)";

// ============================================================
// STRUCTS
// ============================================================

struct Bullet
{
	float x, y;
	bool active;
};

struct Enemy
{
	float x, y;
	float speed;
	bool active;
};

struct Explosion
{
	float x, y;
	int frame;
	float timer;
	bool active;
};

struct Star
{
	float x;
	float y;
	float speed;
	float size;
};

// ============================================================
// GLOBALS
// ============================================================

float playerX = 0.0f;
float playerY = -0.82f;

float deltaTime = 0.0f;
float lastFrame = 0.0f;

float playerVelocity = 0.0f;
float playerAcceleration = 5.0f;
float playerFriction = 4.0f;

float maxPlayerSpeed = 1.8f;
float bulletSpeed = 2.8f;

float enemySpawnTimer = 0.0f;
float enemySpawnDelay = 1.8f;

// متغيرات الإطلاق التلقائي المستمر الجديدة
float bulletSpawnTimer = 0.0f;
float bulletSpawnDelay = 0.15f; // رصاصة كل 0.15 ثانية (إطلاق سريع ومستمر)

int score = 0;

// عدادات منطق اللعبة الجديد
int passedEnemiesCount = 0;   // عداد الطائرات التي تجاوزت اللاعب
int playerCollisionsCount = 0; // عداد الاصطدامات باللاعب
bool isGameOver = false;       // حالة اللعبة (هل انتهت؟)

std::vector<Bullet> bullets;
std::vector<Enemy> enemies;
std::vector<Explosion> explosions;
std::vector<Star> stars;
float backgroundScroll = 0.0f;
float backgroundSpeed = 0.15f;
float shakeTime = 0.0f;
float shakeStrength = 0.0f;

float shakeX = 0.0f;
float shakeY = 0.0f;

// ============================================================
// RESET GAME FUNCTION
// ============================================================
void resetGame()
{
	score = 0;
	passedEnemiesCount = 0;
	playerCollisionsCount = 0;
	playerX = 0.0f;
	playerVelocity = 0.0f;
	isGameOver = false;
	enemies.clear();
	bullets.clear();
	explosions.clear();
	bulletSpawnTimer = 0.0f; // تصفير مؤقت الرصاص عند الإعادة
}

// ============================================================
// SHADER ERROR CHECK
// ============================================================

void checkShader(unsigned int shader)
{
	int success;
	char infoLog[512];

	glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

	if (!success)
	{
		glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
		glGetShaderInfoLog(shader, 512, NULL, infoLog);
		std::cout << "Shader Error:\n" << infoLog << std::endl;
	}
}

// ============================================================
// CREATE SHADER
// ============================================================

unsigned int createShaderProgram()
{
	unsigned int vertexShader = glCreateShader(GL_VERTEX_SHADER);
	glShaderSource(vertexShader, 1, &vertexShaderSource, NULL);
	glCompileShader(vertexShader);
	checkShader(vertexShader);

	unsigned int fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
	glShaderSource(fragmentShader, 1, &fragmentShaderSource, NULL);
	glCompileShader(fragmentShader);
	checkShader(fragmentShader);

	unsigned int shaderProgram = glCreateProgram();
	glAttachShader(shaderProgram, vertexShader);
	glAttachShader(shaderProgram, fragmentShader);
	glLinkProgram(shaderProgram);

	glDeleteShader(vertexShader);
	glDeleteShader(fragmentShader);

	return shaderProgram;
}

// ============================================================
// LOAD TEXTURE
// ============================================================

unsigned int loadTexture(const char* path)
{
	unsigned int texture;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);

	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	stbi_set_flip_vertically_on_load(true);

	int width, height, channels;
	unsigned char* data = stbi_load(path, &width, &height, &channels, 0);

	if (!data)
	{
		std::cout << "Failed to load texture: " << path << std::endl;
		return 0;
	}

	GLenum format = channels == 4 ? GL_RGBA : GL_RGB;

	glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
	glGenerateMipmap(GL_TEXTURE_2D);
	stbi_image_free(data);

	return texture;
}

// ============================================================
// DRAW NORMAL SPRITE
// ============================================================

void drawSprite(unsigned int VBO, float x, float y, float width, float height)
{
	float vertices[] =
	{
		x - width, y - height, 0.0f, 0.0f,
		x + width, y - height, 1.0f, 0.0f,
		x + width, y + height, 1.0f, 1.0f,

		x + width, y + height, 1.0f, 1.0f,
		x - width, y + height, 0.0f, 1.0f,
		x - width, y - height, 0.0f, 0.0f
	};

	glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_DYNAMIC_DRAW);
	glDrawArrays(GL_TRIANGLES, 0, 6);
}

// ============================================================
// DRAW EXPLOSION FRAME
// ============================================================
void drawExplosion(unsigned int VBO, float x, float y, float width, float height, int frame)
{
	const int columns = 5;
	const int rows = 4;

	float frameWidth = 1.0f / columns;
	float frameHeight = 1.0f / rows;

	int column = frame % columns;
	int row = frame / columns;

	float uMin = column * frameWidth;
	float uMax = uMin + frameWidth;

	float vMax = 1.0f - (row * frameHeight);
	float vMin = vMax - frameHeight;

	float vertices[] =
	{
		x - width, y - height, uMin, vMin,
		x + width, y - height, uMax, vMin,
		x + width, y + height, uMax, vMax,

		x + width, y + height, uMax, vMax,
		x - width, y + height, uMin, vMax,
		x - width, y - height, uMin, vMin
	};

	glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_DYNAMIC_DRAW);
	glDrawArrays(GL_TRIANGLES, 0, 6);
}

// ============================================================
// COLLISION
// ============================================================

bool checkCollision(float ax, float ay, float aw, float ah, float bx, float by, float bw, float bh)
{
	return
		ax + aw > bx - bw &&
		ax - aw < bx + bw &&
		ay + ah > by - bh &&
		ay - ah < by + bh;
}

// ============================================================
// CLEANUP
// ============================================================

void cleanupVectors()
{
	bullets.erase(std::remove_if(bullets.begin(), bullets.end(), [](Bullet& b) { return !b.active; }), bullets.end());
	enemies.erase(std::remove_if(enemies.begin(), enemies.end(), [](Enemy& e) { return !e.active; }), enemies.end());
	explosions.erase(std::remove_if(explosions.begin(), explosions.end(), [](Explosion& e) { return !e.active; }), explosions.end());
}

void framebuffer_size_callback(GLFWwindow* window, int width, int height)
{
	glViewport(0, 0, width, height);
}

// ============================================================
// MAIN
// ============================================================

int main()
{
	srand((unsigned int)time(0));

	glfwInit();
	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

	GLFWwindow* window = glfwCreateWindow(WIDTH, HEIGHT, "Space Shooter - Game Over System", NULL, NULL);

	glfwMakeContextCurrent(window);
	glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
	glfwSwapInterval(1);

	gladLoadGLLoader((GLADloadproc)glfwGetProcAddress);

	int screenWidth, screenHeight;
	glfwGetFramebufferSize(window, &screenWidth, &screenHeight);
	glViewport(0, 0, screenWidth, screenHeight);

	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	// ========================================================
	// VAO / VBO
	// ========================================================

	unsigned int VAO, VBO;
	glGenVertexArrays(1, &VAO);
	glGenBuffers(1, &VBO);

	glBindVertexArray(VAO);
	glBindBuffer(GL_ARRAY_BUFFER, VBO);

	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
	glEnableVertexAttribArray(0);

	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
	glEnableVertexAttribArray(1);

	// ========================================================
	// SHADER
	// ========================================================

	unsigned int shaderProgram = createShaderProgram();
	int overrideColorLoc = glGetUniformLocation(shaderProgram, "overrideColor");

	// ========================================================
	// TEXTURES
	// ========================================================

	unsigned int playerTexture = loadTexture("assets/player.png");
	unsigned int enemyTexture = loadTexture("assets/enemy.png");
	unsigned int bulletTexture = loadTexture("assets/laser.png");
	unsigned int explosionTexture = loadTexture("assets/explosion_sheet.png");
	unsigned int backgroundTexture = loadTexture("assets/background.jpg");
	unsigned int flameTexture = loadTexture("assets/flame.png");

	// ========================================================
	// CREATE STARFIELD
	// ========================================================

	for (int i = 0; i < 120; i++)
	{
		Star s;
		s.x = ((rand() % 2000) / 1000.0f) - 1.0f;
		s.y = ((rand() % 2000) / 1000.0f) - 1.0f;
		s.speed = 0.15f + ((rand() % 100) / 500.0f);
		s.size = 0.002f + ((rand() % 100) / 50000.0f);
		stars.push_back(s);
	}

	// ========================================================
	// GAME LOOP
	// ========================================================

	while (!glfwWindowShouldClose(window))
	{
		float currentFrame = glfwGetTime();
		deltaTime = currentFrame - lastFrame;
		lastFrame = currentFrame;

		// إدخال إعادة اللعب في حال الخسارة
		if (isGameOver)
		{
			if (glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS)
			{
				resetGame();
			}
		}

		if (!isGameOver) // لا يتم تحديث منطق اللعبة إلا إذا كانت اللعبة مستمرة
		{
			if (shakeTime > 0.0f)
			{
				shakeTime -= deltaTime;
				shakeX = ((rand() % 100) / 100.0f - 0.5f) * shakeStrength;
				shakeY = ((rand() % 100) / 100.0f - 0.5f) * shakeStrength;
			}
			else
			{
				shakeX = 0.0f; shakeY = 0.0f;
			}

			// UPDATE STARS
			for (auto& s : stars)
			{
				s.y -= s.speed * deltaTime;
				if (s.y < -1.1f)
				{
					s.y = 1.1f;
					s.x = ((rand() % 2000) / 1000.0f) - 1.0f;
				}
			}

			// INPUT & MOVEMENT
			if (glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS)
				playerVelocity -= playerAcceleration * deltaTime;

			if (glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS)
				playerVelocity += playerAcceleration * deltaTime;

			playerVelocity -= playerVelocity * playerFriction * deltaTime;

			if (playerVelocity > maxPlayerSpeed) playerVelocity = maxPlayerSpeed;
			if (playerVelocity < -maxPlayerSpeed) playerVelocity = -maxPlayerSpeed;

			playerX += playerVelocity * deltaTime;

			if (playerX > 0.9f) playerX = 0.9f;
			if (playerX < -0.9f) playerX = -0.9f;

			// ========================================================
			// نظام الإطلاق التلقائي المستمر بمرور الوقت (بدون ضغط)
			// ========================================================
			bulletSpawnTimer += deltaTime;
			if (bulletSpawnTimer >= bulletSpawnDelay)
			{
				Bullet bullet;
				bullet.x = playerX;
				bullet.y = playerY + 0.08f;
				bullet.active = true;
				bullets.push_back(bullet);
				bulletSpawnTimer = 0.0f;
			}
			// ========================================================

			// UPDATE BULLETS
			for (auto& bullet : bullets)
			{
				if (!bullet.active) continue;
				bullet.y += bulletSpeed * deltaTime;
				if (bullet.y > 1.2f) bullet.active = false;
			}

			// SPAWN ENEMIES
			enemySpawnTimer += deltaTime;
			if (enemySpawnTimer >= enemySpawnDelay)
			{
				Enemy enemy;
				enemy.x = ((rand() % 1800) / 1000.0f) - 0.9f;
				enemy.y = 1.1f;
				enemy.speed = 0.4f;
				enemy.active = true;
				enemies.push_back(enemy);
				enemySpawnTimer = 0.0f;
			}

			// UPDATE ENEMIES + CHECK PASSED PLANES
			for (auto& enemy : enemies)
			{
				if (!enemy.active) continue;
				enemy.y -= enemy.speed * deltaTime;
				enemy.x += sin(glfwGetTime() * 3.0f + enemy.y * 5.0f) * 0.35f * deltaTime;

				// شرط التجاوز: إذا نزلت الطائرة تحت الشاشة
				if (enemy.y < -1.1f)
				{
					enemy.active = false;
					passedEnemiesCount++; // زيادة العداد
					std::cout << "Passed Planes: " << passedEnemiesCount << "/8" << std::endl;
				}

				// شرط الاصطدام باللاعب: فحص تصادم الطائرة مع مجسم اللاعب الرئيسي
				if (checkCollision(playerX, playerY, 0.08f, 0.08f, enemy.x, enemy.y, 0.07f, 0.07f))
				{
					enemy.active = false;
					playerCollisionsCount++; // زيادة عداد الاصطدامات باللاعب
					std::cout << "Player Collisions: " << playerCollisionsCount << "/4" << std::endl;

					// إحداث انفجار مكان اللاعب عند الاصطدام
					Explosion e;
					e.x = enemy.x; e.y = enemy.y;
					e.frame = 0; e.timer = 0.0f; e.active = true;
					explosions.push_back(e);

					shakeTime = 0.3f;
					shakeStrength = 0.03f;
				}
			}

			// ============================================================
			// 🚀 فحص تصادم الرصاص مع طائرات الأعداء (Bullet-Enemy Collision)
			// ============================================================
			for (auto& bullet : bullets)
			{
				if (!bullet.active) continue;

				for (auto& enemy : enemies)
				{
					if (!enemy.active) continue;

					// فحص التداخل بين أبعاد الرصاصة وأبعاد طائرة العدو
					if (checkCollision(bullet.x, bullet.y, 0.02f, 0.05f, enemy.x, enemy.y, 0.07f, 0.07f))
					{
						bullet.active = false;  // إخفاء الرصاصة
						enemy.active = false;   // تدمير طائرة العدو
						score += 10;            // إضافة نقاط للسكور عند القتل

						std::cout << "Enemy Destroyed! Score: " << score << std::endl;

						// توليد تأثير الانفجار في مكان الاصطدام
						Explosion e;
						e.x = enemy.x;
						e.y = enemy.y;
						e.frame = 0;
						e.timer = 0.0f;
						e.active = true;
						explosions.push_back(e);

						break; // الخروج من حلقة الأعداء الحالية للرصاصة لأنها تحطمت بالفعل
					}
				}
			}
			// ============================================================

			// فحص شروط الفشل المطلوبة
			if (passedEnemiesCount >= 8 || playerCollisionsCount >= 4)
			{
				isGameOver = true;
				std::cout << "GAME OVER! Press 'R' to Restart." << std::endl;
			}
		}

		// UPDATE EXPLOSIONS (ستستمر الحركة لإنهاء الانفجارات الأخيرة حتى لو انتهت اللعبة)
		for (auto& e : explosions)
		{
			if (!e.active) continue;
			e.timer += deltaTime;
			if (e.timer >= 0.06f)
			{
				e.frame++;
				e.timer = 0.0f;
			}
			if (e.frame >= 17) e.active = false;
		}

		cleanupVectors();

		// ====================================================
		// DRAW
		// ====================================================

		glClearColor(0.0f, 0.0f, 0.05f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);

		glUseProgram(shaderProgram);
		glBindVertexArray(VAO);

		// إذا انتهت اللعبة نقوم بصبغ الشاشة باللون الأحمر الداكن
		if (isGameOver)
			glUniform4f(overrideColorLoc, 1.0f, 0.3f, 0.3f, 1.0f); // فلتر أحمر للخسارة
		else
			glUniform4f(overrideColorLoc, 1.0f, 1.0f, 1.0f, 1.0f); // الألوان الطبيعية

		// BACKGROUND
		glBindTexture(GL_TEXTURE_2D, backgroundTexture);
		drawSprite(VBO, 0.0f, 0.0f, 1.0f, 1.0f);

		// ENGINE FLAME
		if (!isGameOver)
		{
			float enginePulse = sin(glfwGetTime() * 15.0f) * 0.01f;
			glBlendFunc(GL_SRC_ALPHA, GL_ONE);
			glBindTexture(GL_TEXTURE_2D, flameTexture);
			drawSprite(VBO, playerX, playerY - 0.11f, 0.04f + enginePulse, 0.08f + enginePulse);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		}

		// STARFIELD
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		glBindTexture(GL_TEXTURE_2D, bulletTexture);
		for (auto& s : stars)
		{
			drawSprite(VBO, s.x, s.y, s.size, s.size * 2.0f);
		}
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

		// PLAYER (لا يرسم إذا تحطم تماماً أو انتهت اللعبة لإبراز الخسارة)
		if (!isGameOver)
		{
			glBindTexture(GL_TEXTURE_2D, playerTexture);
			drawSprite(VBO, playerX + shakeX, playerY + shakeY, 0.08f, 0.08f);
		}

		// BULLETS
		glBindTexture(GL_TEXTURE_2D, bulletTexture);
		for (auto& bullet : bullets)
		{
			if (!bullet.active) continue;
			glBlendFunc(GL_SRC_ALPHA, GL_ONE);
			drawSprite(VBO, bullet.x, bullet.y - 0.05f, 0.01f, 0.08f);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			drawSprite(VBO, bullet.x, bullet.y, 0.02f, 0.05f);
		}

		// ENEMIES
		glBindTexture(GL_TEXTURE_2D, enemyTexture);
		for (auto& enemy : enemies)
		{
			if (!enemy.active) continue;
			drawSprite(VBO, enemy.x + shakeX, enemy.y + shakeY, 0.07f, 0.07f);
		}

		// EXPLOSIONS
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
		glBindTexture(GL_TEXTURE_2D, explosionTexture);
		for (auto& e : explosions)
		{
			if (!e.active) continue;
			drawExplosion(VBO, e.x, e.y, 0.12f, 0.12f, e.frame);
		}
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

		glfwSwapBuffers(window);
		glfwPollEvents();
	}

	// ========================================================
	// CLEANUP
	// ========================================================

	glDeleteTextures(1, &playerTexture);
	glDeleteTextures(1, &enemyTexture);
	glDeleteTextures(1, &bulletTexture);
	glDeleteTextures(1, &explosionTexture);
	glDeleteTextures(1, &backgroundTexture);
	glDeleteTextures(1, &flameTexture);

	glDeleteProgram(shaderProgram);
	glDeleteBuffers(1, &VBO);
	glDeleteVertexArrays(1, &VAO);

	glfwTerminate();
	return 0;
}
