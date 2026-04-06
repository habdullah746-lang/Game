/*============================================================ =
//   SkyInvaders  –  SFML 3.0
//   Build (MSVC / MinGW example):
//     g++ -std=c++17 main.cpp -lsfml-graphics -lsfml-window
//                             -lsfml-system -o SkyInvaders
//
//   No external image files needed – all graphics are drawn
//   procedurally.  A font is loaded from the system; on Windows
//   it finds Arial automatically.  Copy arial.ttf next to the
//   exe as a fallback.
// =============================================================

#include <SFML/Graphics.hpp>
#include <vector>
#include <string>
#include <fstream>
#include <cstdlib>
#include <ctime>
#include <cmath>
#include <algorithm>
#include <cstdint>

using namespace std;

// ─────────────────────────────────────────
//  CONSTANTS
// ─────────────────────────────────────────
const unsigned WIN_W = 900;
const unsigned WIN_H = 700;
const int      SCORE_TO_WIN = 500;
const string   HS_FILE = "skyinvaders_hs.dat";

enum class GameState { MENU, PLAYING, GAME_OVER, GAME_WON };

// ─────────────────────────────────────────
//  HIGH SCORE  (persisted to disk)
// ─────────────────────────────────────────
int loadHighScore()
{
    ifstream f(HS_FILE);
    int s = 0;
    if (f) f >> s;
    return s;
}
void saveHighScore(int score)
{
    int cur = loadHighScore();
    if (score > cur) { ofstream f(HS_FILE); if (f) f << score; }
}

// ─────────────────────────────────────────
//  SCROLLING STAR FIELD
// ─────────────────────────────────────────
struct Star { float x, y, speed, radius; uint8_t brightness; };

vector<Star> generateStars(int n)
{
    vector<Star> s(n);
    for (auto& st : s) {
        int tier = rand() % 3;
        st.x = (float)(rand() % WIN_W);
        st.y = (float)(rand() % WIN_H);
        st.radius = 0.5f + tier * 0.55f;
        st.speed = 0.25f + tier * 0.65f;
        st.brightness = (uint8_t)(110 + rand() % 145);
    }
    return s;
}
void updateStars(vector<Star>& stars)
{
    for (auto& s : stars) {
        s.y += s.speed;
        if (s.y > (float)WIN_H + 2.f) { s.y = -2.f; s.x = (float)(rand() % WIN_W); }
    }
}
void drawStars(sf::RenderWindow& win, const vector<Star>& stars)
{
    for (const auto& s : stars) {
        sf::CircleShape c(s.radius);
        c.setPosition(sf::Vector2f(s.x, s.y));
        c.setFillColor(sf::Color(s.brightness, s.brightness, s.brightness));
        win.draw(c);
    }
}

// ─────────────────────────────────────────
//  BACKGROUND  (deep-space atmosphere)
// ─────────────────────────────────────────
void drawBackground(sf::RenderWindow& win)
{
    // Deep space base
    sf::RectangleShape bg(sf::Vector2f((float)WIN_W, (float)WIN_H));
    bg.setFillColor(sf::Color(4, 6, 22));
    win.draw(bg);

    // Soft nebula clouds
    struct Nebula { float x, y, r; sf::Color col; };
    static const Nebula nebulae[] = {
        { 80,  180, 260, sf::Color(30, 0,  70,  35) },
        { 600, 80,  200, sf::Color(0,  25, 65,  30) },
        { 400, 500, 180, sf::Color(0,  40, 30,  25) },
    };
    for (auto& n : nebulae) {
        sf::CircleShape c(n.r);
        c.setFillColor(n.col);
        c.setPosition(sf::Vector2f(n.x, n.y));
        win.draw(c);
    }
}

// ─────────────────────────────────────────
//  SCROLLING PLANETS (parallax decoration)
// ─────────────────────────────────────────
struct Planet {
    sf::CircleShape body;
    float x, y, speed;

    Planet(float px, float py, float r, sf::Color col, float spd)
        : x(px), y(py), speed(spd)
    {
        body.setRadius(r);
        body.setFillColor(col);
        // subtle ring using outline
        body.setOutlineColor(sf::Color(col.r, col.g, col.b, 55));
        body.setOutlineThickness(r * 0.18f);
        body.setPosition(sf::Vector2f(x, y));
    }

    void update()
    {
        y += speed;
        float r = body.getRadius();
        if (y > (float)WIN_H + r * 2 + 10)
            y = -(r * 2 + 10);
        body.setPosition(sf::Vector2f(x, y));
    }

    void draw(sf::RenderWindow& win) { win.draw(body); }
};

// ─────────────────────────────────────────
//  EXPLOSION  (particle burst)
// ─────────────────────────────────────────
struct Particle { sf::CircleShape shape; sf::Vector2f vel; float life, maxLife; };

class Explosion
{
    vector<Particle> parts;
public:
    bool done = false;

    Explosion(float x, float y)
    {
        static const sf::Color palette[] = {
            sf::Color(255, 200, 0), sf::Color(255, 120, 0),
            sf::Color(255,  60,60), sf::Color(255, 240,180)
        };
        for (int i = 0; i < 22; ++i) {
            float angle = (float)(rand() % 360) * 3.14159f / 180.f;
            float spd = 0.7f + (rand() % 38) / 10.f;
            float r = 1.5f + rand() % 4;
            float life = 0.22f + (rand() % 7) * 0.07f;
            Particle p;
            p.vel = { cosf(angle) * spd, sinf(angle) * spd };
            p.life = life;
            p.maxLife = life;
            p.shape.setRadius(r);
            p.shape.setPosition(sf::Vector2f(x - r, y - r));
            p.shape.setFillColor(palette[rand() % 4]);
            parts.push_back(p);
        }
    }

    void update(float dt)
    {
        bool any = false;
        for (auto& p : parts) {
            if (p.life <= 0.f) continue;
            any = true;
            p.life -= dt;
            p.shape.move(p.vel);
            p.vel *= 0.93f;                             // friction
            auto c = p.shape.getFillColor();
            c.a = (uint8_t)max(0.f, p.life / p.maxLife * 255.f);
            p.shape.setFillColor(c);
        }
        done = !any;
    }

    void draw(sf::RenderWindow& win)
    {
        for (auto& p : parts)
            if (p.life > 0.f) win.draw(p.shape);
    }
};

// ─────────────────────────────────────────
//  BULLET
// ─────────────────────────────────────────
class Bullet
{
public:
    sf::RectangleShape body, glow;
    float speed;
    bool fromPlayer;

    Bullet(float x, float y, bool player) : fromPlayer(player)
    {
        if (player) {
            body.setSize(sf::Vector2f(4.f, 22.f));
            body.setFillColor(sf::Color(0, 230, 255));
            body.setPosition(sf::Vector2f(x - 2.f, y - 22.f));
            glow.setSize(sf::Vector2f(11.f, 30.f));
            glow.setFillColor(sf::Color(0, 180, 255, 50));
            glow.setPosition(sf::Vector2f(x - 5.5f, y - 26.f));
            speed = -15.f;
        }
        else {
            body.setSize(sf::Vector2f(3.f, 18.f));
            body.setFillColor(sf::Color(255, 70, 0));
            body.setPosition(sf::Vector2f(x - 1.5f, y));
            glow.setSize(sf::Vector2f(8.f, 24.f));
            glow.setFillColor(sf::Color(255, 100, 0, 48));
            glow.setPosition(sf::Vector2f(x - 4.f, y - 3.f));
            speed = 6.5f;
        }
    }

    void update()
    {
        body.move(sf::Vector2f(0.f, speed));
        glow.move(sf::Vector2f(0.f, speed));
    }

    bool isOffScreen() const
    {
        float y = body.getPosition().y;
        return y < -60.f || y >(float)WIN_H + 60.f;
    }

    sf::FloatRect getBounds() const { return body.getGlobalBounds(); }

    void draw(sf::RenderWindow& win) { win.draw(glow); win.draw(body); }
};

// ─────────────────────────────────────────
//  PLAYER  –  fictional jet fighter
//
//  Looks like a sleek delta-wing interceptor
//  rendered entirely from SFML ConvexShapes.
// ─────────────────────────────────────────
class Player
{
    // ── Shapes ──────────────────────────────────────────────────
    sf::ConvexShape fuselage;   // central body
    sf::ConvexShape leftWing, rightWing;
    sf::ConvexShape leftFin, rightFin;   // rear stabilisers
    sf::CircleShape cockpit;
    sf::CircleShape engineGlow;
    sf::CircleShape muzzleFlash;

    // ── State ────────────────────────────────────────────────────
    float   glowT = 0.f;
    float   muzzleT = 0.f;
    bool    invincible = false;
    bool    blinkVis = true;
    sf::Clock iTimer, blinkTimer;

    // ── Build all shapes (local coords, origin = top-left of fuselage BB) ──
    void build()
    {
        // Fuselage – narrow delta shape, nose pointing UP
        fuselage.setPointCount(7);
        fuselage.setPoint(0, sf::Vector2f(25.f, 0.f));   // nose
        fuselage.setPoint(1, sf::Vector2f(34.f, 28.f));
        fuselage.setPoint(2, sf::Vector2f(33.f, 62.f));
        fuselage.setPoint(3, sf::Vector2f(29.f, 72.f));   // tail right
        fuselage.setPoint(4, sf::Vector2f(21.f, 72.f));   // tail left
        fuselage.setPoint(5, sf::Vector2f(17.f, 62.f));
        fuselage.setPoint(6, sf::Vector2f(16.f, 28.f));
        fuselage.setFillColor(sf::Color(50, 110, 200));
        fuselage.setOutlineColor(sf::Color(130, 200, 255));
        fuselage.setOutlineThickness(1.5f);

        // Left wing – swept delta
        leftWing.setPointCount(5);
        leftWing.setPoint(0, sf::Vector2f(16.f, 22.f));
        leftWing.setPoint(1, sf::Vector2f(0.f, 60.f));
        leftWing.setPoint(2, sf::Vector2f(4.f, 72.f));
        leftWing.setPoint(3, sf::Vector2f(14.f, 68.f));
        leftWing.setPoint(4, sf::Vector2f(20.f, 48.f));
        leftWing.setFillColor(sf::Color(32, 80, 158));
        leftWing.setOutlineColor(sf::Color(90, 160, 240));
        leftWing.setOutlineThickness(1.f);

        // Right wing (mirror)
        rightWing.setPointCount(5);
        rightWing.setPoint(0, sf::Vector2f(34.f, 22.f));
        rightWing.setPoint(1, sf::Vector2f(50.f, 60.f));
        rightWing.setPoint(2, sf::Vector2f(46.f, 72.f));
        rightWing.setPoint(3, sf::Vector2f(36.f, 68.f));
        rightWing.setPoint(4, sf::Vector2f(30.f, 48.f));
        rightWing.setFillColor(sf::Color(32, 80, 158));
        rightWing.setOutlineColor(sf::Color(90, 160, 240));
        rightWing.setOutlineThickness(1.f);

        // Left tail fin
        leftFin.setPointCount(3);
        leftFin.setPoint(0, sf::Vector2f(21.f, 60.f));
        leftFin.setPoint(1, sf::Vector2f(10.f, 80.f));
        leftFin.setPoint(2, sf::Vector2f(21.f, 76.f));
        leftFin.setFillColor(sf::Color(24, 60, 130));
        leftFin.setOutlineColor(sf::Color(70, 140, 220));
        leftFin.setOutlineThickness(1.f);

        // Right tail fin
        rightFin.setPointCount(3);
        rightFin.setPoint(0, sf::Vector2f(29.f, 60.f));
        rightFin.setPoint(1, sf::Vector2f(40.f, 80.f));
        rightFin.setPoint(2, sf::Vector2f(29.f, 76.f));
        rightFin.setFillColor(sf::Color(24, 60, 130));
        rightFin.setOutlineColor(sf::Color(70, 140, 220));
        rightFin.setOutlineThickness(1.f);

        // Cockpit canopy
        cockpit.setRadius(9.5f);
        cockpit.setOrigin(sf::Vector2f(9.5f, 9.5f));
        cockpit.setFillColor(sf::Color(160, 235, 255, 215));
        cockpit.setOutlineColor(sf::Color(210, 250, 255));
        cockpit.setOutlineThickness(1.f);

        // Engine afterburner glow
        engineGlow.setRadius(12.f);
        engineGlow.setOrigin(sf::Vector2f(12.f, 12.f));

        // Muzzle flash at gun tip
        muzzleFlash.setRadius(9.f);
        muzzleFlash.setOrigin(sf::Vector2f(9.f, 9.f));
        muzzleFlash.setFillColor(sf::Color(0, 220, 255, 210));
    }

    void sync()      // keep all parts locked to fuselage position
    {
        sf::Vector2f p = fuselage.getPosition();
        leftWing.setPosition(p);
        rightWing.setPosition(p);
        leftFin.setPosition(p);
        rightFin.setPosition(p);
        cockpit.setPosition(p + sf::Vector2f(25.f, 14.f));
        engineGlow.setPosition(p + sf::Vector2f(25.f, 82.f));
        muzzleFlash.setPosition(p + sf::Vector2f(25.f, -9.f));
    }

public:
    int  health = 5;
    int  score = 0;
    float speed = 5.5f;
    sf::Clock shootClock;

    Player() { build(); reset(); }

    void reset()
    {
        fuselage.setPosition(sf::Vector2f((float)(WIN_W / 2) - 25.f, (float)WIN_H - 130.f));
        health = 5; score = 0;
        invincible = false; blinkVis = true; muzzleT = 0.f;
        sync();
    }

    void handleInput()
    {
        sf::Vector2f mv(0.f, 0.f);
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A) ||
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left))   mv.x -= speed;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D) ||
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right))  mv.x += speed;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W) ||
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up))     mv.y -= speed;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S) ||
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down))   mv.y += speed;

        fuselage.move(mv);

        // Clamp – player stays in lower ~55% of screen
        sf::Vector2f pos = fuselage.getPosition();
        pos.x = max(0.f, min(pos.x, (float)WIN_W - 55.f));
        pos.y = max((float)WIN_H * 0.44f, min(pos.y, (float)WIN_H - 88.f));
        fuselage.setPosition(pos);
        sync();
    }

    void takeDamage()
    {
        if (!invincible) {
            health--;
            invincible = true;
            blinkVis = true;
            iTimer.restart();
            blinkTimer.restart();
        }
    }

    void shootFlash() { muzzleT = 0.085f; }

    void update(float dt)
    {
        // Animated engine glow (pulsing cyan)
        glowT += dt * 5.f;
        uint8_t ga = (uint8_t)(95 + 95 * sinf(glowT));
        engineGlow.setFillColor(sf::Color(0, 160, 255, ga));

        if (muzzleT > 0.f) muzzleT -= dt;

        if (invincible) {
            if (iTimer.getElapsedTime().asSeconds() > 1.8f) {
                invincible = false;
                blinkVis = true;
            }
            else if (blinkTimer.getElapsedTime().asMilliseconds() > 85) {
                blinkVis = !blinkVis;
                blinkTimer.restart();
            }
        }
    }

    void draw(sf::RenderWindow& win)
    {
        if (!blinkVis) return;
        win.draw(engineGlow);
        win.draw(leftFin);
        win.draw(rightFin);
        win.draw(leftWing);
        win.draw(rightWing);
        win.draw(fuselage);
        win.draw(cockpit);
        if (muzzleT > 0.f) win.draw(muzzleFlash);
    }

    sf::Vector2f getGunPos() { return fuselage.getPosition() + sf::Vector2f(25.f, -2.f); }
    sf::FloatRect getBounds() { return fuselage.getGlobalBounds(); }
    bool alive() const { return health > 0; }
    bool canShoot() { return shootClock.getElapsedTime().asSeconds() > 0.20f; }
    void resetShoot() { shootClock.restart(); }
};

// ─────────────────────────────────────────
//  ENEMY  –  classic "Zeta-class" saucer
//
//  Design: green metallic disc, translucent
//  dome, 3 pulsing under-lights (red/yellow/blue),
//  slight horizontal oscillation.
// ─────────────────────────────────────────
class Enemy
{
    sf::CircleShape disc;        // flattened to an ellipse via setScale
    sf::CircleShape dome;        // transparent blister on top
    sf::CircleShape lights[3];   // R/G/B running lights underneath
    float oscT = 0.f;
    float speed;
    sf::Clock shootClock;
    float shootInterval;

public:
    bool alive = true;

    Enemy(float x, int wave)
    {
        speed = 1.0f + wave * 0.22f;
        shootInterval = max(0.65f, 2.1f - wave * 0.11f);

        // ── Disc body ─────────────────────────────────────────────
        disc.setRadius(33.f);
        disc.setScale(sf::Vector2f(1.f, 0.35f));    // flatten → ellipse
        disc.setFillColor(sf::Color(18, 155, 65));
        disc.setOutlineColor(sf::Color(65, 245, 120));
        disc.setOutlineThickness(2.5f);
        disc.setPosition(sf::Vector2f(x - 33.f, -60.f));

        // ── Dome ─────────────────────────────────────────────────
        dome.setRadius(18.f);
        dome.setScale(sf::Vector2f(1.f, 0.72f));
        dome.setFillColor(sf::Color(90, 255, 170, 175));
        dome.setOutlineColor(sf::Color(170, 255, 205));
        dome.setOutlineThickness(1.f);
        dome.setPosition(sf::Vector2f(x - 18.f, -72.f));

        // ── Under-lights ─────────────────────────────────────────
        for (int i = 0; i < 3; ++i) {
            lights[i].setRadius(5.f);
            lights[i].setOrigin(sf::Vector2f(5.f, 5.f));
        }
        // positions set inside update()
    }

    void update()
    {
        oscT += 0.018f;
        float dx = sinf(oscT) * 1.1f;

        disc.move(sf::Vector2f(dx, speed));
        dome.move(sf::Vector2f(dx, speed));

        // Sync lights under the disc
        sf::Vector2f dp = disc.getPosition();
        lights[0].setPosition(sf::Vector2f(dp.x + 9.f, dp.y + 9.f));
        lights[1].setPosition(sf::Vector2f(dp.x + 28.f, dp.y + 9.f));
        lights[2].setPosition(sf::Vector2f(dp.x + 47.f, dp.y + 9.f));

        // Pulse each light colour
        float p = fabsf(sinf(oscT * 5.f));
        lights[0].setFillColor(sf::Color((uint8_t)(160 + 95 * p), 40, 40));
        lights[1].setFillColor(sf::Color(255, (uint8_t)(160 + 95 * p), 0));
        lights[2].setFillColor(sf::Color(40, 60, (uint8_t)(160 + 95 * p)));
    }

    bool isOffScreen() const { return disc.getPosition().y > (float)WIN_H + 65.f; }

    bool tryShoot()
    {
        if (disc.getPosition().y > 0.f &&
            shootClock.getElapsedTime().asSeconds() > shootInterval)
        {
            shootClock.restart();
            return true;
        }
        return false;
    }

    sf::Vector2f getCenter() const
    {
        sf::Vector2f p = disc.getPosition();
        return { p.x + 33.f, p.y + 11.5f };
    }

    sf::FloatRect getBounds() const { return disc.getGlobalBounds(); }

    void draw(sf::RenderWindow& win)
    {
        for (auto& l : lights) win.draw(l);
        win.draw(disc);
        win.draw(dome);
    }
};

// ─────────────────────────────────────────
//  TEXT UTILITY
// ─────────────────────────────────────────
sf::Text makeText(const sf::Font& font,
    const string& str, unsigned size, sf::Color fill)
{
    sf::Text t(font);
    t.setString(str);
    t.setCharacterSize(size);
    t.setFillColor(fill);
    return t;
}

// Centre a text object around (cx, cy)
void centreText(sf::Text& t, float cx, float cy)
{
    sf::FloatRect lb = t.getLocalBounds();
    t.setOrigin(sf::Vector2f(lb.position.x + lb.size.x * 0.5f,
        lb.position.y + lb.size.y * 0.5f));
    t.setPosition(sf::Vector2f(cx, cy));
}

// ─────────────────────────────────────────
//  HUD  (top-right panel)
// ─────────────────────────────────────────
void drawHUD(sf::RenderWindow& win, const sf::Font& font,
    int score, int health, int wave)
{
    const float PX = (float)WIN_W - 238.f;
    const float PY = 8.f;
    const float PW = 228.f;
    const float PH = 100.f;

    sf::RectangleShape panel(sf::Vector2f(PW, PH));
    panel.setFillColor(sf::Color(0, 5, 30, 190));
    panel.setOutlineColor(sf::Color(0, 140, 255, 150));
    panel.setOutlineThickness(1.5f);
    panel.setPosition(sf::Vector2f(PX - 2.f, PY));
    win.draw(panel);

    // Score
    auto tScore = makeText(font, "SCORE  " + to_string(score), 18,
        sf::Color(0, 220, 255));
    tScore.setPosition(sf::Vector2f(PX + 8.f, PY + 8.f));
    win.draw(tScore);

    // Wave
    auto tWave = makeText(font, "WAVE   " + to_string(wave), 18,
        sf::Color(255, 200, 50));
    tWave.setPosition(sf::Vector2f(PX + 8.f, PY + 34.f));
    win.draw(tWave);

    // Hull label
    auto tHull = makeText(font, "HULL", 16, sf::Color(180, 190, 200));
    tHull.setPosition(sf::Vector2f(PX + 8.f, PY + 62.f));
    win.draw(tHull);

    // Health bar (graphical)
    sf::RectangleShape barBg(sf::Vector2f(148.f, 13.f));
    barBg.setFillColor(sf::Color(20, 20, 45, 220));
    barBg.setOutlineColor(sf::Color(50, 80, 120));
    barBg.setOutlineThickness(1.f);
    barBg.setPosition(sf::Vector2f(PX + 52.f, PY + 64.f));
    win.draw(barBg);

    float pct = (float)max(0, health) / 5.f;
    sf::RectangleShape bar(sf::Vector2f(148.f * pct, 13.f));
    bar.setFillColor(health > 2 ? sf::Color(40, 210, 90) : sf::Color(210, 45, 45));
    bar.setPosition(sf::Vector2f(PX + 52.f, PY + 64.f));
    win.draw(bar);
}

// ─────────────────────────────────────────
//  MENU SCREEN
// ─────────────────────────────────────────
void drawMenu(sf::RenderWindow& win, const sf::Font& font,
    int sel, bool showHS, int highScore)
{
    float cx = (float)WIN_W * 0.5f;

    // ── Title ──────────────────────────────────────────────────
    auto title = makeText(font, "SKY  INVADERS", 70, sf::Color(0, 220, 255));
    title.setOutlineColor(sf::Color(0, 55, 115));
    title.setOutlineThickness(4.f);
    centreText(title, cx, 118.f);
    win.draw(title);

    auto sub = makeText(font, "Defend the skies — destroy every invader", 19,
        sf::Color(100, 175, 255));
    centreText(sub, cx, 188.f);
    win.draw(sub);

    // ── Decorative divider ──────────────────────────────────────
    sf::RectangleShape line(sf::Vector2f(440.f, 1.f));
    line.setFillColor(sf::Color(0, 100, 200, 120));
    line.setOrigin(sf::Vector2f(220.f, 0.f));
    line.setPosition(sf::Vector2f(cx, 213.f));
    win.draw(line);

    // ── Menu items ──────────────────────────────────────────────
    static const char* labels[] = { "PLAY", "HIGH SCORE", "QUIT" };
    for (int i = 0; i < 3; ++i) {
        bool selected = (i == sel);

        if (selected) {
            sf::RectangleShape hl(sf::Vector2f(340.f, 52.f));
            hl.setFillColor(sf::Color(0, 38, 28, 130));
            hl.setOutlineColor(sf::Color(0, 200, 145, 175));
            hl.setOutlineThickness(1.5f);
            hl.setOrigin(sf::Vector2f(170.f, 26.f));
            hl.setPosition(sf::Vector2f(cx, 300.f + i * 74.f));
            win.draw(hl);
        }

        sf::Color col = selected ? sf::Color(0, 255, 195) : sf::Color(165, 172, 195);
        auto item = makeText(font, labels[i], 34, col);
        if (selected) { item.setOutlineColor(sf::Color(0, 80, 55)); item.setOutlineThickness(2.f); }
        centreText(item, cx, 300.f + i * 74.f);
        win.draw(item);

        if (selected) {
            auto arrow = makeText(font, ">", 30, sf::Color(0, 230, 175));
            sf::FloatRect ib = item.getGlobalBounds();
            arrow.setPosition(sf::Vector2f(ib.position.x - 36.f, ib.position.y));
            win.draw(arrow);
        }
    }

    // ── High score panel ────────────────────────────────────────
    if (showHS) {
        sf::RectangleShape hsBg(sf::Vector2f(320.f, 60.f));
        hsBg.setFillColor(sf::Color(0, 0, 50, 225));
        hsBg.setOutlineColor(sf::Color(0, 170, 255));
        hsBg.setOutlineThickness(2.f);
        hsBg.setOrigin(sf::Vector2f(160.f, 30.f));
        hsBg.setPosition(sf::Vector2f(cx, 545.f));
        win.draw(hsBg);

        auto hs = makeText(font, "BEST : " + to_string(highScore), 26, sf::Color(255, 218, 0));
        centreText(hs, cx, 545.f);
        win.draw(hs);
    }

    // ── Controls hint ───────────────────────────────────────────
    auto ctrl = makeText(font, "UP/DOWN  navigate     ENTER/SPACE  select", 14,
        sf::Color(75, 100, 135));
    centreText(ctrl, cx, (float)WIN_H - 38.f);
    win.draw(ctrl);

    auto ctrl2 = makeText(font, "In-game:  WASD/Arrows move     SPACE shoot     ESC pause", 14,
        sf::Color(60, 80, 115));
    centreText(ctrl2, cx, (float)WIN_H - 18.f);
    win.draw(ctrl2);
}

// ─────────────────────────────────────────
//  GAME-OVER / WIN OVERLAY
// ─────────────────────────────────────────
void drawOverlay(sf::RenderWindow& win, const sf::Font& font,
    GameState state, int score, int hs)
{
    float cx = (float)WIN_W * 0.5f;

    sf::RectangleShape dim(sf::Vector2f((float)WIN_W, (float)WIN_H));
    dim.setFillColor(sf::Color(0, 0, 0, 168));
    win.draw(dim);

    if (state == GameState::GAME_OVER) {
        auto t = makeText(font, "GAME  OVER", 74, sf::Color(255, 38, 38));
        t.setOutlineColor(sf::Color(100, 0, 0)); t.setOutlineThickness(4.f);
        centreText(t, cx, 215.f);
        win.draw(t);
    }
    else {
        auto t = makeText(font, "MISSION  COMPLETE!", 58, sf::Color(0, 255, 150));
        t.setOutlineColor(sf::Color(0, 75, 50)); t.setOutlineThickness(3.5f);
        centreText(t, cx, 215.f);
        win.draw(t);
    }

    auto sc = makeText(font, "Score :  " + to_string(score), 36, sf::Color(255, 200, 100));
    centreText(sc, cx, 316.f);
    win.draw(sc);

    auto hsT = makeText(font, "Best  :  " + to_string(hs), 28, sf::Color(255, 218, 0));
    centreText(hsT, cx, 370.f);
    win.draw(hsT);

    auto pr = makeText(font, "Press  ENTER  to return to menu", 22, sf::Color(140, 195, 255));
    centreText(pr, cx, 445.f);
    win.draw(pr);
}

// ─────────────────────────────────────────
//  MAIN
// ─────────────────────────────────────────
int main()
{
    srand((unsigned)time(nullptr));

    sf::RenderWindow window(
        sf::VideoMode(sf::Vector2u(WIN_W, WIN_H)),
        "SkyInvaders"
    );
    window.setFramerateLimit(60);

    // ── Font loading (tries common system locations) ────────────
    sf::Font font;
    bool fontOK = false;
    const char* fontPaths[] = {
        "arial.ttf",                                              // local folder
        "C:/Windows/Fonts/arial.ttf",                            // Windows
        "C:/Windows/Fonts/calibri.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",       // Linux
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/Library/Fonts/Arial.ttf",                              // macOS
        "/System/Library/Fonts/Supplemental/Arial.ttf"
    };
    for (auto& fp : fontPaths) {
        if (font.openFromFile(fp)) { fontOK = true; break; }
    }
    if (!fontOK) {
        // Last-ditch: some platforms embed a default font path
        // If this still fails, place arial.ttf next to the exe.
        return -1;
    }

    // ── Stars ──────────────────────────────────────────────────
    auto stars = generateStars(230);

    // ── Parallax planets ───────────────────────────────────────
    Planet planet1(120.f, -120.f, 110.f, sf::Color(52, 22, 72, 108), 0.06f);
    Planet planet2(720.f, 260.f, 72.f, sf::Color(22, 52, 72, 95), 0.04f);

    // ── Game objects ───────────────────────────────────────────
    Player           player;
    vector<Bullet>   bullets;
    vector<Enemy>    enemies;
    vector<Explosion> explosions;

    GameState state = GameState::MENU;
    int  highScore = loadHighScore();
    int  wave = 1;
    int  nextWaveScore = 20;
    float spawnInterval = 2.4f;
    int  menuSel = 0;
    bool showHS = false;

    sf::Clock spawnClock, deltaClock;

    // ── Main loop ──────────────────────────────────────────────
    while (window.isOpen())
    {
        float dt = deltaClock.restart().asSeconds();
        dt = min(dt, 0.05f);      // cap to avoid spiral of death

        // ── Events ─────────────────────────────────────────────
        while (auto ev = window.pollEvent())
        {
            if (ev->is<sf::Event::Closed>()) { window.close(); break; }

            if (const auto* kp = ev->getIf<sf::Event::KeyPressed>())
            {
                auto key = kp->code;

                if (state == GameState::MENU)
                {
                    if (key == sf::Keyboard::Key::Up)
                        menuSel = (menuSel + 2) % 3;
                    if (key == sf::Keyboard::Key::Down)
                        menuSel = (menuSel + 1) % 3;

                    if (key == sf::Keyboard::Key::Enter ||
                        key == sf::Keyboard::Key::Space)
                    {
                        if (menuSel == 0)          // ── PLAY ──
                        {
                            player.reset();
                            bullets.clear(); enemies.clear(); explosions.clear();
                            wave = 1; nextWaveScore = 20; spawnInterval = 2.4f;
                            spawnClock.restart();
                            state = GameState::PLAYING;
                            showHS = false;
                        }
                        else if (menuSel == 1)     // ── HIGH SCORE ──
                        {
                            showHS = !showHS;
                        }
                        else                       // ── QUIT ──
                        {
                            window.close();
                        }
                    }
                }
                else if (state == GameState::GAME_OVER ||
                    state == GameState::GAME_WON)
                {
                    if (key == sf::Keyboard::Key::Enter ||
                        key == sf::Keyboard::Key::Escape)
                    {
                        highScore = loadHighScore();
                        state = GameState::MENU;
                    }
                }
                else if (state == GameState::PLAYING)
                {
                    if (key == sf::Keyboard::Key::Escape)
                        state = GameState::MENU;
                }
            }
        }

        // ── Update – always ────────────────────────────────────
        updateStars(stars);
        planet1.update();
        planet2.update();

        // ── Update – gameplay only ─────────────────────────────
        if (state == GameState::PLAYING)
        {
            player.handleInput();
            player.update(dt);

            // Player shoot
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Space) &&
                player.canShoot())
            {
                sf::Vector2f gp = player.getGunPos();
                bullets.emplace_back(gp.x, gp.y, true);
                player.resetShoot();
                player.shootFlash();
            }

            // Spawn enemies (count grows with wave)
            if (spawnClock.getElapsedTime().asSeconds() > spawnInterval)
            {
                int count = 1 + (wave - 1) / 2;
                for (int i = 0; i < count; ++i) {
                    float ex = 70.f + rand() % (WIN_W - 140);
                    enemies.emplace_back(ex, wave);
                }
                spawnClock.restart();
            }

            // Update enemies + enemy shooting
            for (int i = (int)enemies.size() - 1; i >= 0; --i)
            {
                enemies[i].update();

                if (enemies[i].tryShoot()) {
                    sf::Vector2f c = enemies[i].getCenter();
                    bullets.emplace_back(c.x, c.y + 12.f, false);
                }

                if (enemies[i].isOffScreen())
                    enemies.erase(enemies.begin() + i);
            }

            // Update bullets
            for (int i = (int)bullets.size() - 1; i >= 0; --i) {
                bullets[i].update();
                if (bullets[i].isOffScreen())
                    bullets.erase(bullets.begin() + i);
            }

            // ── Collision: player bullets vs enemies ──────────
            for (int i = (int)bullets.size() - 1; i >= 0; --i)
            {
                if (!bullets[i].fromPlayer) continue;

                bool hit = false;
                for (int j = (int)enemies.size() - 1; j >= 0; --j)
                {
                    if (bullets[i].getBounds().findIntersection(enemies[j].getBounds()))
                    {
                        sf::Vector2f c = enemies[j].getCenter();
                        explosions.emplace_back(c.x, c.y);
                        enemies.erase(enemies.begin() + j);

                        player.score += 10;
                        if (player.score > highScore) highScore = player.score;

                        // Wave-up
                        if (player.score >= nextWaveScore) {
                            wave++;
                            nextWaveScore += 20;
                            spawnInterval = max(0.52f, spawnInterval - 0.27f);
                        }

                        // Win condition
                        if (player.score >= SCORE_TO_WIN) {
                            saveHighScore(player.score);
                            state = GameState::GAME_WON;
                        }

                        hit = true;
                        break;
                    }
                }
                if (hit) bullets.erase(bullets.begin() + i);
            }

            // ── Collision: enemy bullets vs player ────────────
            for (int i = (int)bullets.size() - 1; i >= 0; --i)
            {
                if (bullets[i].fromPlayer) continue;
                if (bullets[i].getBounds().findIntersection(player.getBounds()))
                {
                    player.takeDamage();
                    bullets.erase(bullets.begin() + i);
                    if (!player.alive()) {
                        saveHighScore(player.score);
                        state = GameState::GAME_OVER;
                    }
                }
            }

            // ── Collision: enemy body vs player ───────────────
            for (int i = (int)enemies.size() - 1; i >= 0; --i)
            {
                if (enemies[i].getBounds().findIntersection(player.getBounds()))
                {
                    sf::Vector2f c = enemies[i].getCenter();
                    explosions.emplace_back(c.x, c.y);
                    enemies.erase(enemies.begin() + i);
                    player.takeDamage();
                    if (!player.alive()) {
                        saveHighScore(player.score);
                        state = GameState::GAME_OVER;
                    }
                }
            }

            // Update explosions
            for (int i = (int)explosions.size() - 1; i >= 0; --i) {
                explosions[i].update(dt);
                if (explosions[i].done)
                    explosions.erase(explosions.begin() + i);
            }
        }

        // ── Draw ───────────────────────────────────────────────
        window.clear();
        drawBackground(window);
        planet1.draw(window);
        planet2.draw(window);
        drawStars(window, stars);

        if (state == GameState::PLAYING)
        {
            // Faint divider showing player movement zone
            sf::RectangleShape div(sf::Vector2f((float)WIN_W, 1.f));
            div.setFillColor(sf::Color(0, 70, 110, 55));
            div.setPosition(sf::Vector2f(0.f, (float)WIN_H * 0.44f));
            window.draw(div);

            for (auto& e : enemies)    e.draw(window);
            for (auto& b : bullets)    b.draw(window);
            for (auto& ex : explosions) ex.draw(window);
            player.draw(window);
            drawHUD(window, font, player.score, player.health, wave);
        }
        else if (state == GameState::MENU)
        {
            drawMenu(window, font, menuSel, showHS, highScore);
        }
        else  // GAME_OVER or GAME_WON
        {
            // Keep game elements visible in background behind overlay
            for (auto& e : enemies)    e.draw(window);
            for (auto& b : bullets)    b.draw(window);
            for (auto& ex : explosions) ex.draw(window);
            player.draw(window);
            drawHUD(window, font, player.score, player.health, wave);
            drawOverlay(window, font, state, player.score, highScore);
        }

        window.display();
    }

    return 0;
}
*/