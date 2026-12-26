/* vita-elf-create écrit ses tables entre la fin du code et le début des données : 8 Ko lui sont réservés, sinon
   la construction échoue quand le code finit juste avant une limite de 64 Ko. */
SECTIONS
{
  .reserve_sce (READONLY) : { LONG(0) }
  . = . + 0x2000;
}
INSERT AFTER .eh_frame;
