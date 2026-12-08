#pragma once
// Animal Orbs (pets) do Castle Crashers: ids 1..31 (o jogo le animal_unlocks[1..31]).
// Nomes na ordem da Animal Ark (wiki miraheze, arquivos 1..29); 30/31 sao ids que a
// engine aceita mas sem nome publico confirmado nesta versao - exibidos genericamente.
// Este header e' puro (sem windows.h): compilavel no host para testes.

inline const char* PetNameForType(int type) {
    switch (type) {
    case 0:  return "nenhum";
    case 1:  return "Cardinal";
    case 2:  return "Owlet";
    case 3:  return "Rammy";
    case 4:  return "Frogglet";
    case 5:  return "Monkeyface";
    case 6:  return "BiPolar Bear";
    case 7:  return "Bitey Bat";
    case 8:  return "Yeti";
    case 9:  return "Troll";
    case 10: return "Snailburt";
    case 11: return "Giraffey";
    case 12: return "Zebra";
    case 13: return "Meowburt";
    case 14: return "Pazzo";
    case 15: return "Burly Bear";
    case 16: return "Hawkster";
    case 17: return "Snoot";
    case 18: return "Piggy";
    case 19: return "Spiny";
    case 20: return "Scratchpaw";
    case 21: return "Seahorse";
    case 22: return "Chicken";
    case 23: return "Install Ball";
    case 24: return "Mr. Buddy";
    case 25: return "Sherbert";
    case 26: return "Pelter";
    case 27: return "Dragonhead";
    case 28: return "Beholder";
    case 29: return "Golden Whale";
    default: return "Orb (tipo 30/31)";
    }
}
inline constexpr int kPetTypeCount = 31; // ids 1..31 aceitos pela engine (unlocks)
