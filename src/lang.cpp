#include "lang.h"

#include <cctype>
#include <cstring>
#include <map>

namespace kv::lang {
namespace {
struct Row { const char *fr, *en, *es; };
// {}: anything, translated too when it is one of these; {#}: a number. The longer one of two that fit stands first.
constexpr Row kWords[] = {
    {"Gilet pare-balles", "Body armor", "Chaleco antibalas"},
    {"Tête", "Head", "Cabeza"},
    {"Lunettes", "Glasses", "Gafas"},
    {"Visage", "Face", "Cara"},
    {"Collier", "Necklace", "Collar"},
    {"Veste, sweat", "Jacket, hoodie", "Chaqueta, sudadera"},
    {"Haut", "Top", "Parte de arriba"},
    {"Gilet", "Vest", "Chaleco"},
    {"Bas", "Bottoms", "Parte de abajo"},
    {"Chaussures", "Shoes", "Zapatos"},
    {"Chaussettes", "Socks", "Calcetines"},
    {"Montre", "Watch", "Reloj"},
    {"Bague", "Ring", "Anillo"},
    {"Bracelet", "Bracelet", "Pulsera"},
    {"Sous-vêtement haut", "Underwear, top", "Ropa interior, arriba"},
    {"Sous-vêtement bas", "Underwear, bottom", "Ropa interior, abajo"},
    {"Leggings", "Leggings", "Mallas"},
    {"Canne à pêche", "Fishing rod", "Caña de pescar"},
    {"Objet {}", "Item {}", "Objeto {}"},
    {"plein à {} %", "{} % full", "lleno al {} %"},
    {"Vide", "Empty", "Vacío"},
    {"et {} autres", "and {} more", "y {} más"},
    {"et {} autre", "and {} more", "y {} más"},
    {"Tout", "All", "Todo"},
    {"Outils", "Tools", "Útiles"},
    {"Fumer", "Smoke", "Fumar"},
    {"Rien", "Nothing", "Nada"},
    {"{} possédés", "{} owned", "{} en total"},
    {"{} possédé", "{} owned", "{} en total"},
    {"Retour", "Back", "Volver"},
    {"Clic : mettre ou enlever", "Click: put on or take off", "Clic: poner o quitar"},
    {"Porté. {}", "Worn. {}", "Puesto. {}"},
    {"Retour au coffre", "Back to the trunk", "Volver al maletero"},
    {"{} arme cachée", "{} hidden gun", "{} arma oculta"},
    {"{} armes cachées", "{} hidden guns", "{} armas ocultas"},
    {"Aucune arme cachée", "No hidden gun", "Ningún arma oculta"},
    {"Aucune arme dans le coffre", "No gun in the trunk", "Ningún arma en el maletero"},
    {"Tenues : clic pour la mettre, clic droit pour y garder ce que vous portez", "Outfits: click to wear one, right click to save what you wear", "Conjuntos: clic para ponerlo, clic derecho para guardar lo que llevas"},
    {"Tenue {#} gardée.", "Outfit {} saved.", "Conjunto {} guardado."},
    {"Tenue {#}", "Outfit {}", "Conjunto {}"},
    {"Garder celle-ci", "Save this one", "Guardar este"},
    {"Réserve du coffre (gilets, packs, parachutes) : {}, molette pour la suite", "Trunk supplies (vests, packs, parachutes): {}, scroll for more", "Reserva del maletero (chalecos, packs, paracaídas): {}, rueda para ver más"},
    {"Réserve du coffre (gilets, packs, parachutes) : {}", "Trunk supplies (vests, packs, parachutes): {}", "Reserva del maletero (chalecos, packs, paracaídas): {}"},
    {"Sacs de butin : {} sur {} places. Touche {} : les voir en grand", "Loot bags: {} of {} places. Key {}: larger view", "Bolsas de botín: {} de {} espacios. Tecla {}: verlas en grande"},
    {"Sacs de butin : {} sur {} places", "Loot bags: {} of {} places", "Bolsas de botín: {} de {} espacios"},
    {"Sacs de butin : {}. Touche {} : les voir en grand", "Loot bags: {}. Key {}: larger view", "Bolsas de botín: {}. Tecla {}: verlas en grande"},
    {"Sacs de butin : {}", "Loot bags: {}", "Bolsas de botín: {}"},
    {"Sac de butin", "Loot bag", "Bolsa de botín"},
    {"Place libre", "Free place", "Espacio libre"},
    {"cachée", "hidden", "oculta"},
    {"Aucune arme", "No gun", "Ningún arma"},
    {"Sac", "Bag", "Bolsa"},
    {"Sac {#}", "Bag {}", "Bolsa {}"},
    {"Aucun sac dans ce coffre", "No bag in this trunk", "No hay bolsas en este maletero"},
    {"Le jeu met le casque tout seul quand vous prenez une moto.", "The game puts the helmet on when you ride a motorbike.", "El juego pone el casco solo cuando subes a una moto."},
    {"Les tenues se changent au coffre d'une voiture.", "Outfits are changed at a car trunk.", "Los conjuntos se cambian en el maletero de un coche."},
    {"Glissez le sac vers la gauche pour le prendre.", "Drag the bag to the left to take it.", "Arrastra la bolsa a la izquierda para cogerla."},
    {"Glissez le sac vers la droite pour le ranger.", "Drag the bag to the right to store it.", "Arrastra la bolsa a la derecha para guardarla."},
    {"Ouvrez le coffre d'une voiture pour y ranger un sac.", "Open a car trunk to store a bag in it.", "Abre el maletero de un coche para guardar una bolsa."},
    {"Pour l'instant, cela se prend avec le bouton du jeu.", "For now this is taken with the game's own button.", "Por ahora esto se coge con el botón del juego."},
    {"Un instant...", "One moment...", "Un momento..."},
    {"Cette arme n'est que dans le coffre : elle ne se cache pas.", "This gun is only in the trunk: it cannot be hidden.", "Esta arma solo está en el maletero: no se puede ocultar."},
    {"Touches de l'inventaire", "Inventory keys", "Teclas del inventario"},
    {"Appuyez...", "Press...", "Pulsa..."},
    {"Fermer", "Close", "Cerrar"},
    {"Remettre les touches d'origine", "Restore the default keys", "Restaurar las teclas originales"},
    {"Appuyez sur la nouvelle touche, ou un bouton de la souris. Échap : annuler", "Press the new key, or a mouse button. Esc: cancel", "Pulsa la nueva tecla o un botón del ratón. Esc: cancelar"},
    {"Clic ou Entrée : changer. Clic droit ou Suppr : aucune. Flèches : choisir. Échap : fermer", "Click or Enter: change. Right click or Del: none. Arrows: choose. Esc: close", "Clic o Intro: cambiar. Clic derecho o Supr: ninguna. Flechas: elegir. Esc: cerrar"},
    {"Glisser un sac : le prendre ou le ranger", "Drag a bag: take it or store it", "Arrastra una bolsa: cogerla o guardarla"},
    {"Clic : prendre, mettre, utiliser. Glisser : déplacer", "Click: take, wear, use. Drag: move", "Clic: coger, poner, usar. Arrastrar: mover"},
    {"Ouvrez le coffre d'une voiture pour l'afficher ici", "Open a car trunk to see it here", "Abre el maletero de un coche para verlo aquí"},
    {"Je suis devant un casier d'armes", "I am at a gun locker", "Estoy ante una taquilla de armas"},
    {"Équipement", "Equipment", "Equipo"},
    {"Arme primaire", "Primary weapon", "Arma principal"},
    {"Arme secondaire", "Secondary weapon", "Arma secundaria"},
    {"Pistolet 1", "Handgun 1", "Pistola 1"},
    {"Pistolet 2", "Handgun 2", "Pistola 2"},
    {"Mêlée", "Melee", "Cuerpo a cuerpo"},
    {"Explosif", "Explosive", "Explosivo"},
    {"Lampe de poche", "Flashlight", "Linterna"},
    {"Cigarette", "Cigarette", "Cigarrillo"},
    {"Adrénaline", "Adrenaline", "Adrenalina"},
    {"Vêtements", "Clothes", "Ropa"},
    {"VÊTEMENTS", "CLOTHES", "ROPA"},
    {"Casquette", "Hat", "Gorra"},
    {"Masque", "Mask", "Máscara"},
    {"Casque moto", "Motorbike helmet", "Casco de moto"},
    {"Mis à moto", "Worn on a bike", "Puesto en moto"},
    {"Tenue", "Outfit", "Conjunto"},
    {"Poches", "Pockets", "Bolsillos"},
    {"Mains nues", "Bare hands", "Manos vacías"},
    {"Clic : tout ranger", "Click: put away", "Clic: guardar todo"},
    {"Sac dans la main", "Bag in the hand", "Bolsa en la mano"},
    {"Sac sur le dos", "Bag on the back", "Bolsa a la espalda"},
    {"SAC ({})", "BAGS ({})", "BOLSAS ({})"},
    {"SAC", "BAGS", "BOLSAS"},
    {"COFFRE", "TRUNK", "MALETERO"},
    {"CASIER", "LOCKER", "TAQUILLA"},
    {"JETER", "DROP", "TIRAR"},
    {"RANGER", "STORE", "GUARDAR"},
    {"Casier d'armes : clic droit pour cacher ou montrer", "Gun locker: right click to hide or show", "Taquilla: clic derecho para ocultar o mostrar"},
    {"Coffre", "Trunk", "Maletero"},
    {"Sacs de butin", "Loot bags", "Bolsas de botín"},
    {"{} : clic pour utiliser", "{}: click to use", "{}: clic para usar"},
    {"{} : clic pour garder dans les poches", "{}: click to keep in the pockets", "{}: clic para guardar en los bolsillos"},
    {"{} : clic pour prendre une bière", "{}: click to take one beer", "{}: clic para coger una cerveza"},
    {"{} : clic pour boire", "{}: click to drink", "{}: clic para beber"},
    {"{} : clic pour manger", "{}: click to eat", "{}: clic para comer"},
    {"{} : clic pour prendre en main, B pour jeter", "{}: click to hold, B to drop", "{}: clic para empuñar, B para tirar"},
    {"{} : clic pour prendre en main", "{}: click to hold", "{}: clic para empuñar"},
    {"{} : clic pour enlever", "{}: click to take off", "{}: clic para quitar"},
    {"{} : clic pour mettre", "{}: click to put on", "{}: clic para poner"},
    {"B : jeter", "B: drop", "B: tirar"},
    {"B ou clic droit : jeter", "B or right click: drop", "B o clic derecho: tirar"},
    {"Viseur", "Sight", "Mira"},
    {"Canon", "Muzzle", "Cañón"},
    {"Lampe", "Light", "Linterna"},
    {"Poignée", "Grip", "Empuñadura"},
    {"Chargeur", "Magazine", "Cargador"},
    {"Ouvrir l'inventaire", "Open the inventory", "Abrir el inventario"},
    {"À maintenir", "Hold it", "Mantener pulsada"},
    {"Derrière un coffre ouvert", "Behind an open trunk", "Detrás de un maletero abierto"},
    {"Ranger la nourriture", "Store food", "Guardar la comida"},
    {"Avec un produit en main", "With an item in the hand", "Con un producto en la mano"},
    {"Ouvrir ce menu", "Open this menu", "Abrir este menú"},
    {"Langue", "Language", "Idioma"},
    {"Clic : langue suivante", "Click: next language", "Clic: idioma siguiente"},
    {"Aucune", "None", "Ninguna"},
    {"Sert aussi au jeu", "The game uses it too", "El juego también la usa"},
    {"{}. Sert aussi au jeu", "{}. The game uses it too", "{}. El juego también la usa"},
    {"{}. Comme la roue du jeu", "{}. Same as the game's wheel", "{}. Como la rueda del juego"},
    {"{} est déjà prise par le moteur, un mod ou Windows.", "{} is already used by the engine, a mod or Windows.", "{} ya la usa el motor, un mod o Windows."},
    {"{} sert déjà à : {}.", "{} is already used for: {}.", "{} ya sirve para: {}."},
    {"L'inventaire suit la touche de la roue du jeu.", "The inventory follows the key of the game's wheel.", "El inventario sigue la tecla de la rueda del juego."},
    {"Les touches d'origine sont remises.", "The default keys are back.", "Las teclas originales están restauradas."},
    {"Pas possible maintenant.", "Not possible right now.", "Ahora no es posible."},
    {"Pas pendant une mission.", "Not during a mission.", "No durante una misión."},
    {"Cette boisson est vide.", "This drink is empty.", "Esta bebida está vacía."},
    {"Il n'en reste rien.", "Nothing is left of it.", "No queda nada."},
    {"Il n'en reste plus.", "There is none left.", "No queda ninguno."},
    {"Vous en avez déjà {}.", "You already have {}.", "Ya tienes {}."},
    {"L'autre produit est dans les poches.", "The other item is in your pockets.", "El otro producto está en los bolsillos."},
    {"KEVLAR : {}", "KEVLAR: {}", "KEVLAR: {}"},
    {"KEVLAR est prêt. Touches : {}", "KEVLAR is ready. Keys: {}", "KEVLAR está listo. Teclas: {}"},
    {"KEVLAR est prêt : maintenez {} pour l'inventaire, touches : {}", "KEVLAR is ready: hold {} for the inventory, keys: {}", "KEVLAR está listo: mantén {} para el inventario, teclas: {}"},
    {"Le coffre est fermé.", "The trunk is closed.", "El maletero está cerrado."},
    {"Rien à garder.", "Nothing to save.", "Nada que guardar."},
    {"C'est déjà la tenue {} : changez d'abord de vêtements.", "This is already outfit {}: change clothes first.", "Ya es el conjunto {}: cámbiate de ropa primero."},
    {"La tenue n'a pas pu être gardée.", "The outfit could not be saved.", "No se pudo guardar el conjunto."},
    {"Vous portez déjà la tenue {}.", "You already wear outfit {}.", "Ya llevas el conjunto {}."},
    {"{} : par terre.", "{}: on the ground.", "{}: en el suelo."},
    {"{} : dans les poches.", "{}: in your pockets.", "{}: en los bolsillos."},
    {"Rangé", "Stored", "Guardado"},
    {"Plus rien en main.", "Nothing in the hand any more.", "Ya no hay nada en la mano."},
    {"L'inventaire a changé, réessayez.", "The inventory has changed, try again.", "El inventario ha cambiado, inténtalo de nuevo."},
    {"Le jeu a refusé.", "The game refused.", "El juego lo ha rechazado."},
    {"Vous avez changé de personnage.", "You have switched character.", "Has cambiado de personaje."},
    {"Le jeu n'a pas déplacé l'arme.", "The game did not move the gun.", "El juego no ha movido el arma."},
    {"Cet objet ne se prend pas en main ici.", "This item cannot be held here.", "Este objeto no se puede empuñar aquí."},
    {"Arme cachée au casier : le jeu la refuse au coffre.", "Gun hidden in the locker: the game does not take it in the trunk.", "Arma oculta en la taquilla: el juego no la acepta en el maletero."},
    {"Cette arme n'est pas sur vous.", "You do not carry this gun.", "No llevas esta arma."},
    {"L'arme n'est pas venue en main, réessayez.", "The gun did not come to the hand, try again.", "El arma no ha llegado a la mano, inténtalo de nuevo."},
    {"Le jeu garde cette arme.", "The game keeps this gun.", "El juego conserva esta arma."},
    {"Cet objet ne s'utilise pas d'ici.", "This item cannot be used from here.", "Este objeto no se usa desde aquí."},
    {"Le jeu garde l'objet en main.", "The game keeps the item in the hand.", "El juego mantiene el objeto en la mano."},
    {"Le jeu ne sait pas quoi en faire ici.", "The game does not know what to do with it here.", "El juego no sabe qué hacer con esto aquí."},
    {"Ce vêtement n'est plus dans votre garde-robe.", "This piece is no longer in your wardrobe.", "Esta prenda ya no está en tu armario."},
    {"Choisissez plutôt un autre bas.", "Choose other bottoms instead.", "Elige mejor otra parte de abajo."},
    {"Le jeu a refusé ce vêtement.", "The game refused this piece.", "El juego ha rechazado esta prenda."},
    {"Le jeu a gardé ce vêtement.", "The game kept this piece on.", "El juego ha conservado esta prenda."},
    {"Il manque le bas de cette tenue.", "The bottoms of this outfit are missing.", "Falta la parte de abajo de este conjunto."},
    {"Le jeu a refusé une partie de cette tenue.", "The game refused a part of this outfit.", "El juego ha rechazado parte de este conjunto."},
    {"Ce sac ne se prend qu'avec le bouton du jeu.", "This bag can only be taken with the game's own button.", "Esta bolsa solo se coge con el botón del juego."},
    {"Ce sac ne se range qu'avec le bouton du jeu.", "This bag can only be stored with the game's own button.", "Esta bolsa solo se guarda con el botón del juego."},
    {"Vous portez déjà deux sacs.", "You already carry two bags.", "Ya llevas dos bolsas."},
    {"Posez d'abord ce que vous portez.", "Put down what you carry first.", "Suelta primero lo que llevas."},
    {"Le jeu n'a pas donné de sac.", "The game gave no bag.", "El juego no ha dado ninguna bolsa."},
    {"Le butin n'a pas pu être déplacé.", "The loot could not be moved.", "No se pudo mover el botín."},
    {"Une partie du butin est restée dans le coffre.", "Part of the loot stayed in the trunk.", "Parte del botín se ha quedado en el maletero."},
    {"Le sac n'a pas pu être pris. Le butin est dans le coffre.", "The bag could not be taken. The loot is in the trunk.", "No se pudo coger la bolsa. El botín está en el maletero."},
    {"Le butin est sur vous, mais le sac ne se voit pas.", "You have the loot, but the bag is not visible.", "Tienes el botín, pero la bolsa no se ve."},
    {"Le coffre est plein.", "The trunk is full.", "El maletero está lleno."},
    {"Le jeu n'a pas fait de place.", "The game made no room.", "El juego no ha hecho sitio."},
    {"Une partie du butin est restée dans votre sac.", "Part of the loot stayed in your bag.", "Parte del botín se ha quedado en tu bolsa."},
};
constexpr Row kKeys[] = {
    {"Clic molette", "Wheel click", "Clic de rueda"},
    {"Souris 4", "Mouse 4", "Ratón 4"},
    {"Souris 5", "Mouse 5", "Ratón 5"},
    {"Entrée", "Enter", "Intro"},
    {"Verr. maj", "Caps lock", "Bloq. mayús"},
    {"Espace", "Space", "Espacio"},
    {"Retour", "Backspace", "Retroceso"},
    {"Maj gauche", "Left shift", "Mayús izq."},
    {"Maj droite", "Right shift", "Mayús der."},
    {"Ctrl gauche", "Left Ctrl", "Ctrl izq."},
    {"Ctrl droit", "Right Ctrl", "Ctrl der."},
    {"Page haut", "Page up", "Re Pág"},
    {"Page bas", "Page down", "Av Pág"},
    {"Fin", "End", "Fin"},
    {"Début", "Home", "Inicio"},
    {"Gauche", "Left", "Izquierda"},
    {"Haut", "Up", "Arriba"},
    {"Droite", "Right", "Derecha"},
    {"Bas", "Down", "Abajo"},
    {"Inser", "Insert", "Insert"},
    {"Suppr", "Delete", "Supr"},
    {"Aucune", "None", "Ninguna"},
    {"Pavé {}", "Numpad {}", "Num {}"},
    {"Touche {}", "Key {}", "Tecla {}"},
};
Lang g_now = Fr;
const char* of(const Row& r) { return g_now == En ? r.en : g_now == Es ? r.es : r.fr; }
// Does `s` have the form `p`? What stands in the places of {} goes into `found`.
bool fits(const char* p, const std::string& s, size_t at, std::string found[4], int n) {
    for (; *p; ++p, ++at) {
        const bool number = !strncmp(p, "{#}", 3);
        if (number || !strncmp(p, "{}", 2)) {
            if (n >= 4) return false;
            const char* rest = p + (number ? 3 : 2);
            for (size_t end = at + 1; end <= s.size(); ++end) {
                if (number && !isdigit(static_cast<unsigned char>(s[end - 1]))) return false;
                found[n] = s.substr(at, end - at);
                if (fits(rest, s, end, found, n + 1)) return true;
            }
            return false;
        }
        if (at >= s.size() || s[at] != *p) return false;
    }
    return at == s.size();
}
template <size_t N> const Row* look(const Row (&rows)[N], const std::string& s, std::string found[4]) {
    for (const Row& r : rows) if (s == r.fr) return &r;
    for (const Row& r : rows) if (strchr(r.fr, '{') && fits(r.fr, s, 0, found, 0)) return &r;
    return nullptr;
}
std::string filled(const char* words, const std::string found[4]) {
    std::string o;
    int n = 0;
    for (const char* c = words; *c; ++c) if (!strncmp(c, "{}", 2)) { o += tr(found[n++]); ++c; } else o += *c;
    return o;
}
}  // namespace
void use(Lang l) { g_now = l; }
Lang now() { return g_now; }
const char* name(Lang l) { return l == En ? "English" : l == Es ? "Español" : "Français"; }
const char* code(Lang l) { return l == En ? "en" : l == Es ? "es" : "fr"; }
bool from(const std::string& c, Lang* l) { for (int i = 0; i < Langs; ++i) if (c == code(Lang(i))) { *l = Lang(i); return true; } return false; }
bool knows(const std::string& s) { std::string f[4]; return look(kWords, s, f); }
std::string tr(const std::string& s) {
    if (g_now == Fr || s.empty()) return s;
    // The same few words are drawn in every frame.
    static std::map<std::string, std::string> done;
    static Lang of_ = Fr;
    if (of_ != g_now || done.size() > 2000) { done.clear(); of_ = g_now; }
    if (const auto it = done.find(s); it != done.end()) return it->second;
    std::string found[4];
    const Row* r = look(kWords, s, found);
    std::string is = r ? filled(of(*r), found) : s;
    return done[s] = std::move(is);
}
std::string key(const std::string& s) {
    if (g_now == Fr) return s;
    std::string found[4];
    const Row* r = look(kKeys, s, found);
    return r ? filled(of(*r), found) : s;
}
}  // namespace kv::lang
