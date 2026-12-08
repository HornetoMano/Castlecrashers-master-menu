#pragma once
// Castle Bots v0.9 - nomes das armas por id (1..86), para o picker "Arma do P1".
// Fonte: tabela publica de IDs do Remastered (eigenvoid.dev) conferida com o
// f_WeaponStats do MAIN.swf (stats em weapons_table.h, ids 1..86).
// Especiais: 1 = Statless Skinny Sword (beta, sem stats, nao dropa);
// 24 = Rubber-Handle Sword e 81 = 2x4 (exclusivas dos consoles originais).

namespace castlebots {

inline const char* WeaponNameForId(int id) {
    static const char* kNames[87] = {
        "", // 0 (glitched sword: nao usar)
        "Statless Skinny Sword", // 1
        "Skinny Sword", "Thin Sword", "Thick Sword", "Pumpkin Peeler", // 2..5
        "Gladiator Sword", "Butcher Knife", "Half Sword", "Carrot", "Thief Sword", // 6..10
        "Gold Sword", "Dual Prong Sword", "Zigzag", "Playdo Pasta Maker", "Falchion", // 11..15
        "Pointy Sword", "Chewed Up Sword", "Fencer's Foil", "Barbarian Ax", "Pitchfork", // 16..20
        "Curved Sword", "Key Sword", "Apple Peeler", "Rubber-Handle Sword", "Mace", // 21..25
        "Club", "Ugly Mace", "Refined Mace", "Fish", "Wrapped Sword", // 26..30
        "Skeletor Mace", "Clunky Mace", "Snakey Mace", "Rat Beating Bat", "Black Morning Star", // 31..35
        "King's Mace", "Meat Tenderizer", "Leaf", "Sheathed Sword", "Practice Foil", // 36..40
        "Twig", "Leafy Twig", "Light Saber", "Staff", "Wooden Spoon", // 41..45
        "Bone Leg", "Alien Gun", "Fishing Spear", "Lance", "Sai", // 46..50
        "Unicorn Horn", "Ribeye", "Kielbasa", "Lobster", "Umbrella", // 51..55
        "Broad Ax", "Evil Sword", "Ice Sword", "Candlestick", "Panic Mallet", // 56..60
        "Fishing Rod", "Wrench", "NG Lollipop", "Gold Skull Mace", "NG Golden Sword", // 61..65
        "Chainsaw", "Broad Spear", "Glowstick", "Chicken Stick", "Demon Sword", // 66..70
        "Broccoli Sword", "Man Catcher", "Wooden Mace", "Ninja Claw", "Buffalo Mace", // 71..75
        "Electric Eel", "Scissors", "Dinner Fork", "Cattle Prod", "Lightning Bolt", // 76..80
        "2x4", "Wooden Sword", "Cardboard Tube", "Emerald Sword", "Hammer", "Pencil", // 81..86
    };
    if (id < 1 || id > 86) return "";
    return kNames[id];
}

// Rotulo curto p/ as que nao da' pra obter no jogo normalmente (menu).
inline const char* WeaponSpecialTag(int id) {
    switch (id) {
    case 1:  return "beta";
    case 24: return "console";
    case 81: return "console";
    default: return "";
    }
}

} // namespace castlebots
