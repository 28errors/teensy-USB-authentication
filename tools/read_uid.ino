#define IMXRT_OCOTP_BASE 0x401F4000u
#define OCOTP_UID_LOW 0x0610u
#define OCOTP_UID_HIGH 0x0620u

uint64_t read_uid()
{
  volatile uint32_t *lo = (volatile uint32_t *)(IMXRT_OCOTP_BASE + OCOTP_UID_LOW);
  volatile uint32_t *hi = (volatile uint32_t *)(IMXRT_OCOTP_BASE + OCOTP_UID_HIGH);
  uint32_t low = *lo;
  uint32_t high = *hi;
  return ((uint64_t)high << 32) | (uint64_t)low;
}

void setup()
{
  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println("[read_uid] Teensy 4.1 fuse check");

  uint64_t uid = read_uid();
  Serial.print("[read_uid] raw low  = 0x");
  Serial.println((uint32_t)(uid & 0xFFFFFFFF), HEX);
  Serial.print("[read_uid] raw high = 0x");
  Serial.println((uint32_t)(uid >> 32), HEX);

  Serial.print("[read_uid] uid      = 0x");
  Serial.print((uint32_t)(uid >> 32), HEX);
  Serial.println((uint32_t)uid, HEX);

  if (uid == 0) {
    Serial.println("[read_uid] WARNING: both words are zero. Fuses blank, or the");
    Serial.println("[read_uid] addresses are wrong for this core version.");
    Serial.println("[read_uid] Check the NXP RT1060 reference manual chapter 14.");
  } else {
    Serial.println("[read_uid] looks good. This value should survive reboots.");
  }

  Serial.println();
  Serial.println("[read_uid] Reboot and compare. Same uid = it is a real identity.");
}

void loop()
{
  delay(1000);
}
