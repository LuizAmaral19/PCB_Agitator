/*
  -----------------------------------------------------------------------------
  Projeto:        PCB Agitator 
  Descrição:      Máquina para chacoalhar PCB caseira em Percloreto de Ferro (FeCl₃) para fazer a corrosão do cobre
  Autor:          Luiz Henrique da Silva Amaral
  Data:           01/05/2026
  Versão:         1.0
  Plataforma:     Arduino IDE 2.3.6
  Contato:        luizhsamaral@gmail.com
  GitHub:         https://github.com/LuizAmaral19 
  -----------------------------------------------------------------------------

  Hardware:
  - Arduino Nano
  - Display Cristal Líquido 16x02 com módulo I2C
  - Servo motor Tower Pro MG90S
  - Buzzer passivo
  - 2 botões tácteis
  - Potenciômetro de 10k
  - 2 resistores de pull-down de 10k

  Conexões:
  - SDA LCD:                Pino A4
  - SCL LCD:                Pino A5
  - Leitura potenciômetro:  Pino A7  
  - + Buzzer:               Pino D2
  - Botão select:           Pino D3
  - Botão start:            Pino D4
  - Servo motor:            Pino D9

  Notas:
  - 

  Referências:
  - Músicas p/ buzzer: https://dragaosemchama.com/en/2019/02/songs-for-arduino/

  Histórico de versões:
  - v1.0: Primeiro release

  -----------------------------------------------------------------------------
*/

// --- Bibliotecas ---

#include <LiquidCrystal_I2C.h>
#include <Servo.h>

// --- Defines ---

#define NOTE_C4  262
#define NOTE_D4  294
#define NOTE_E4  330
#define NOTE_F4  349
#define NOTE_G4  392
#define NOTE_A4  440
#define NOTE_AS4 466
#define NOTE_C5  523

// --- Mapeamento de Hardware ---

#define buzzer 2      
#define button_select 3
#define button_start  4
#define servo 9
#define pot_pin A7

// --- Variáveis Globais ---

bool lastButtonSelect = LOW;      // Variável para guardar o último estado do botão de select
bool lastButtonStart = LOW;       // Variável para guardar o último estado do botão de start

int pos = 0;                      // Variável para armazenar a posição do servo

int min_dez = 0;                  // Dezenas dos minutos
int min_un = 0;                   // Unidades dos segundos    
int seg_dez = 0;                  // Dezenas dos segundos
int seg_un = 0;                   // Unidades dos segundos

unsigned long timer1 = 0;         // Timer usado para esperar intervalos de tempo em ms
unsigned long shaking_time;       // Variável para armazenar quanto tempo a PCB será chacoalhada

// --- Enum de estados ---
enum EstadoTempo {
  MIN_DEZENA,
  MIN_UNIDADE,
  SEG_DEZENA,
  SEG_UNIDADE,
  CONFIRMADO
};

EstadoTempo estadoAtual = MIN_DEZENA;

// --- Constantes Globais ---

int tempo = 100;                  // Altere isso para deixar a música mais lenta ou mais rápida

// Notas da melodia seguidas pela duração. 4 significa uma semínima, 8 uma colcheia, 16 semicolcheia, e assim por diante. Números negativos são usados para 
// representar notas pontuadas, então -4 significa uma semínima pontuada, ou seja, uma semínima mais uma colcheia. 
// Este código usa PROGMEM para armazenar a melodia na memória flash, pois ela é muito grande para caber na SRAM. 
const int melody[] PROGMEM = {

  NOTE_C5,4, NOTE_G4,8, NOTE_AS4,4, NOTE_A4,8,
  NOTE_G4,16, NOTE_C4,8, NOTE_C4,16, NOTE_G4,16, NOTE_G4,8, NOTE_G4,16,
  NOTE_C5,4, NOTE_G4,8, NOTE_AS4,4, NOTE_A4,8,
  NOTE_G4,2,
  
  NOTE_C5,4, NOTE_G4,8, NOTE_AS4,4, NOTE_A4,8,
  NOTE_G4,16, NOTE_C4,8, NOTE_C4,16, NOTE_G4,16, NOTE_G4,8, NOTE_G4,16,
  NOTE_F4,8, NOTE_E4,8, NOTE_D4,8, NOTE_C4,8,
  NOTE_C4,2,

  NOTE_C5,4, NOTE_G4,8, NOTE_AS4,4, NOTE_A4,8,
  NOTE_G4,16, NOTE_C4,8, NOTE_C4,16, NOTE_G4,16, NOTE_G4,8, NOTE_G4,16,
  NOTE_C5,4, NOTE_G4,8, NOTE_AS4,4, NOTE_A4,8,
  NOTE_G4,2,

};

int notes = sizeof(melody) / sizeof(melody[0]) / 2; // sizeof retorna o número de bytes, cada int possui dois bytes (16 bits).
                                                    // Há dois valores por nota (frequência e duração), então cada nota ocupa quatro bytes
int wholenote = (60000 * 4) / tempo;                // Calcula a duração de uma semibreve (nota inteira) em ms
int divider = 0, noteDuration = 0;

// --- Objetos ---

LiquidCrystal_I2C lcd(0x27,16,2);
Servo myservo;

// --- Protótipo das funções ---

void detectButton();
void millis_delay(unsigned long wait_time);
void EndOfCycle_music();
void select_start(unsigned long shaking_time);
void time_select();
void updateDisplay();

// --- Configurações Iniciais (Setup) ---

void setup() {

  // Inicializa o monitor serial
  Serial.begin(9600);

  // Anexa o servo conectado no pino 9 ao objeto myservo
  myservo.attach(servo);                              
  
  // Inicializa o display de LCD
  lcd.init();                       
  lcd.backlight();

  // Inicializa pinos como entradas os saídas
  pinMode(buzzer, OUTPUT);
  pinMode(button_select, INPUT);
  pinMode(button_start, INPUT);
  pinMode(pot_pin, INPUT);

  // Exibe tela inicial uma única vez
  updateDisplay();

} // end setup()

// --- Loop Principal ---

void loop() {
  
  if(estadoAtual != CONFIRMADO){
    time_select();
  } else{
    select_start(shaking_time);
  }

} // end loop()

// ============= Uptade do display LCD =============

void updateDisplay(){

  lcd.setCursor(0,0);
  lcd.print("Insira o tempo: ");

  lcd.setCursor(4,1);
  lcd.print(min_dez);
  lcd.print(min_un);
  lcd.print(":");
  lcd.print(seg_dez);
  lcd.print(seg_un);
  lcd.print("   ");

  lcd.noCursor();
  lcd.noBlink();
  
  switch(estadoAtual){
    case MIN_DEZENA:
      lcd.setCursor(4,1);
      break; 
    case MIN_UNIDADE:
      lcd.setCursor(5,1);
      break; 
    case SEG_DEZENA:
      lcd.setCursor(7,1);
      break; 
    case SEG_UNIDADE:
      lcd.setCursor(8,1);
      break;         
    default:
      break;   
  }

  if(estadoAtual != CONFIRMADO){
    lcd.blink();
  }

} // end updateDisplay()



// ============= Seleção de tempo de chacoalhamento =============

void time_select(){

  int pot_voltage = analogRead(pot_pin);
  bool changed = false;

  switch(estadoAtual){
    case MIN_DEZENA:{
      int novo = map(pot_voltage, 0, 1023, 0, 5);
      if(novo != min_dez){
        min_dez = novo;
        changed = true;
      }
      break;
    }
    case MIN_UNIDADE:{
      int novo = map(pot_voltage, 0, 1023, 0, 9);
      if(novo != min_un){
        min_un = novo;
        changed = true;
      }
      break;
    }
    case SEG_DEZENA:{
      int novo = map(pot_voltage, 0, 1023, 0, 5);
      if(novo != seg_dez){
        seg_dez = novo;
        changed = true;
      }
      break;
    }
    case SEG_UNIDADE:{
      int novo = map(pot_voltage, 0, 1023, 0, 9);
      if(novo != seg_un){
        seg_un = novo;
        changed = true;
      }
      break;
    }
  }

  if(changed){
    updateDisplay();
  }

  detectButton();

} // end time_select()

// ============= Detecta quando o botão é pressionado =============

void detectButton(){

  bool atual = digitalRead(button_select);

  if(atual == HIGH && lastButtonSelect == LOW){
    millis_delay(50);

    estadoAtual = (EstadoTempo)(estadoAtual + 1);

    if(estadoAtual > CONFIRMADO){
      estadoAtual = CONFIRMADO;
    }

    if(estadoAtual == CONFIRMADO){
      shaking_time = ((unsigned long)(min_dez * 10 + min_un)) * 60000UL + ((unsigned long)(seg_dez * 10 + seg_un)) * 1000UL;
      lcd.clear();
      lcd.noBlink();
      lcd.setCursor(0,0);
      lcd.print("Tempo: OK");
      lcd.setCursor(0,1);
      lcd.print("Start p/ iniciar");
    } else{
      updateDisplay();
    }
  }

  lastButtonSelect = atual;

} // end detectButton()

// ============= Inicia o ciclo de chacoalhagem =============

void select_start(unsigned long shaking_time){

  bool atualStart = digitalRead(button_start);
  if(atualStart == HIGH && lastButtonStart == LOW){
    millis_delay(50);

    unsigned long inicio = millis();
    unsigned long ultimoUpdate = 0;
    
    while(millis() - inicio < shaking_time){
      // Atualiza o display a cada 1 segundo
      unsigned long decorrido = millis() - inicio;
      if(decorrido - ultimoUpdate >= 1000){
        ultimoUpdate = decorrido;

        unsigned long restante_ms = shaking_time - decorrido;
        unsigned long restante_s = restante_ms/1000;

        int r_min = restante_s / 60;
        int r_seg = restante_s % 60;

        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Agitando...");
        lcd.setCursor(0, 1);
        lcd.print("Faltam: ");

        // Imprime MM:SS com zero à esquerda
        if(r_min < 10) lcd.print("0");
        lcd.print(r_min);
        lcd.print(":");
        if(r_seg < 10) lcd.print("0");
        lcd.print(r_seg);
      }
      // Vai de 0 a 180
      for(pos = 0; pos <= 180; pos += 1){
        myservo.write(pos);
        millis_delay(4);
        if(millis() - inicio >= shaking_time){
          break;
        }
      }
      // Vai de 180 a 0
      for(pos = 180; pos >= 0; pos -= 1){
        myservo.write(pos);
        millis_delay(4);
        if(millis() - inicio >= shaking_time){
          break;
        }
      }
    }

    myservo.write(90);
    lcd.clear();
    lcd.setCursor(0,0);
    lcd.print("Ciclo concluido!");

    EndOfCycle_music();

    estadoAtual = MIN_DEZENA;
    min_dez = min_un = seg_dez = seg_un = 0;
    updateDisplay();
  }

  lastButtonStart = atualStart;

} // void select_start(unsigned long shaking_time)

// ============= Delay usando a função millis =============

void millis_delay(int wait_time){

  timer1 = millis();
  while(millis() - timer1 < wait_time);
  timer1 = 0;

} // end void millis_delay(int wait_time)

// ============= Música de fim de ciclo =============

void EndOfCycle_music(){

  // iterate over the notes of the melody.
  // Remember, the array is twice the number of notes (notes + durations)
  for (int thisNote = 0; thisNote < notes * 2; thisNote = thisNote + 2) {

    // calculates the duration of each note
    divider = pgm_read_word_near(melody+thisNote + 1);
    if (divider > 0) {
      // regular note, just proceed
      noteDuration = (wholenote) / divider;
    } else if (divider < 0) {
      // dotted notes are represented with negative durations!!
      noteDuration = (wholenote) / abs(divider);
      noteDuration *= 1.5; // increases the duration in half for dotted notes
    }

    // we only play the note for 90% of the duration, leaving 10% as a pause
    tone(buzzer, pgm_read_word_near(melody+thisNote), noteDuration * 0.9);

    // Wait for the specief duration before playing the next note.
    delay(noteDuration);

    // stop the waveform generation before the next note.
    noTone(buzzer);
  }
} // end void EndOfCycle_music()