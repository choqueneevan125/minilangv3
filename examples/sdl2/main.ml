// Fenêtre : flèches pour bouger le carré, Échap ou la croix pour quitter
import window;

window("MiniLang", 640, 480);

int x = 300;
int y = 220;
bool open = true;

while (open) {
    open = win_running();
    if (win_key("Escape")) { open = false; }
    if (win_key("Left") && x > 0) { x -= 5; }
    if (win_key("Right") && x < 600) { x += 5; }
    if (win_key("Up") && y > 0) { y -= 5; }
    if (win_key("Down") && y < 440) { y += 5; }

    win_clear(20, 20, 30);
    win_rect(x, y, 40, 40, 255, 140, 0);
    win_present();
}

win_close();
