rcheevos (RetroAchievements), licença MIT (arquivo LICENSE).
Origem: https://github.com/RetroAchievements/rcheevos, tag v12.5.0, commit 1433173220a7eaede6a9ed7a18e94117be1821e0.
Copiados sem mudança: include/ e src/. Ficaram de fora: o RAIntegration (rc_client_raintegration*, só Windows),
o rc_libretro (não usamos libretro), o hash de jogos cifrados do 3DS (hash_encrypted.c e aes.*; compilado com
RC_HASH_NO_ENCRYPTED) e os arquivos .natvis/module.modulemap.
Para atualizar: baixar a nova versão, conferir o commit da tag e repetir a cópia com as mesmas exclusões.
