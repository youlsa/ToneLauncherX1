/*
 Korean for buttons, questions and messages, the help is in display_help.c. Names of effects and parameters stay English.
 After adding text, run fonts/generate.py: the font only holds the characters used in the display files.
*/

#include "sdkconfig.h"
#include "display_korean.h"


#include <string.h>
#include "lvgl.h"
#include "screens.h"
#include "ui_language.h"
#include "fonts/ui_fonts.h"

typedef struct
{
    const char* english;
    const char* korean;
} tTranslation;

static const tTranslation Translations[] =
{
    {"Preset Description...", "프리셋 설명..."},

    // menu, preset list and performance mode
    {"List", "목록"},
    {"Settings", "설정"},
    {"Help", "도움말"},
    {"About", "정보"},
    {"Device", "기기"},
    {"LCD Pixel Clock", "LCD 픽셀 클록"},
    {"Reset All Settings", "모든 설정 초기화"},
    {"Knobs", "노브"},
    {"Graph", "그래프"},
    {"The heights are an estimate", "높이는 추정값"},
    {"The length and shape are an estimate", "잔향 길이와 형태는 추정값"},
    {"dB is an estimate", "dB는 추정값"},
    {"The dashed part is an estimate", "점선은 추정 (Ratio 비공개)"},
    {"Select Preset", "프리셋 선택"},
    {"Close", "닫기"},
    {"Slide up or down", "상하로 조절"},
    {"Favorites", "즐겨찾기"},
    {"No favorites yet. Tap a star in the list.", "즐겨찾기 없음. 목록에서 별표로 추가"},
    {"Perform", "공연 모드"},
    {"Previous", "이전"},
    {"Next", "다음"},
    {"Hold to exit", "길게 눌러 종료"},
    {"Lock", "화면 잠금"},
    {"Locked. Hold to unlock", "잠금 상태. 길게 눌러 해제"},
    {"Setlist", "세트리스트"},
    {"Start", "시작"},
    {"Stop", "종료"},
    {"Clear", "삭제"},
    {"Last one", "마지막"},
    {"Tap the presets on the right\nin the order you play them.", "연주 순서대로\n오른쪽 프리셋을 선택하세요."},
    {"Clear the setlist?", "곡을 전부 삭제할까요?"},
    {"The presets themselves stay.", "프리셋은 유지됩니다."},
    {"The setlist is empty", "세트리스트에 곡 없음"},
    {"The setlist is full", "세트리스트 최대 곡 수 도달"},
    {"Which setlist?", "세트리스트 선택"},
    {"%d songs", "%d곡"},
    {"Keep scene", "Scene 유지"},
    {"Keep BPM", "BPM 유지"},
    {"Get BPM", "현재 BPM"},
    {"Done", "완료"},
    {"Write a song title", "곡 제목 입력"},
    {"Song title", "곡 제목"},
    {"The setlist was changed. Try again.", "세트리스트 변경됨. 재시도하세요."},
    {"The scene of this song is empty", "이 곡의 Scene 비어 있음"},
    {"Cancel", "취소"},
    {"Reset", "초기화"},
    {"Go back to which tone?", "톤 되돌리기"},
    {"The reference tone is chosen with Save.\nIf you never did, it is the one the controller saw first.",
     "기준 톤은 저장 버튼으로 지정합니다.\n미지정 시 최초 연결 당시의 톤입니다."},
    {"Tone before the changes", "변경 전 톤"},
    {"Reference tone: %s only", "기준 톤: %s만"},
    {"Reference tone: whole preset", "기준 톤: 프리셋 전체"},
    {"Tone saved", "톤 저장 완료"},
    {"Nothing was changed yet", "변경 없음"},
    {"A: before the changes", "A: 변경 전"},
    {"B: with the changes", "B: 변경 후"},
    {"Copy", "복사"},
    {"Copy %s", "%s 복사"},
    {"Only the settings of this effect.\nThe copy is gone when the power goes off.",
     "이 이펙트 값만 복사\n전원을 끄면 삭제"},
    {"Copy from this preset", "현재 프리셋에서 복사"},
    {"Paste here: %s", "붙여넣기: %s"},
    {"Copied. Paste it in another preset.", "복사 완료. 다른 프리셋에서 붙여넣기"},
    {"Pasted", "붙여넣기 완료"},
    {"Nothing to paste", "붙여넣을 값 없음"},
    {"No first value", "초기값 없음"},
    {"Preset changed. Try again.", "프리셋 변경됨. 재시도하세요."},
    {"No reference tone yet", "기준 톤 없음"},
    {"Reset all settings?", "전체 설정을 초기화할까요?"},
    {"Settings, favorites, setlist and texts return to default, then it restarts.\nTones in the pedal stay.",
     "설정, 즐겨찾기, 세트리스트, 메모 삭제 후 재시작합니다.\n페달의 톤은 유지됩니다."},
    {"Undo", "톤 되돌리기"},

    // scenes and microphones
    {"Empty", "비어 있음"},
    {"In use", "사용 중"},
    {"Saved", "저장됨"},
    {"Changed", "수정됨"},
    {"Nothing saved here yet", "저장된 톤 없음"},
    {"Save this tone where?", "저장 위치 선택"},
    {"A tone that is there already is replaced.", "기존 톤은 현재 톤으로 교체됩니다."},
    {"As the reference tone", "기준 톤으로 저장"},
    {"Replace this scene?", "이 Scene을 교체할까요?"},
    {"The saved tone is replaced by the current one.", "저장된 톤이 현재 톤으로 교체됩니다."},
    {"Save", "저장"},
    {"Picture", "그림"},
    {"By name", "자동"},
    {"Clean", "클린"},
    {"Crunch", "크런치"},
    {"High Gain", "하이게인"},
    {"Bass Amps", "베이스"},
    {"Pedals", "페달"},
    {"Mics only work with the VIR cabinet.", "마이크는 Cab이 VIR일 때만\n적용됩니다."},
    {"Switch to VIR", "VIR로 변경"},

    // messages
    {"Not saved", "저장 실패"},
    {"The tone is still loading. Try again.", "톤 전송 중. 잠시 후 재시도하세요."},
    {"Connect the pedal first", "페달 연결 필요"},
    {"Keep holding to reset the settings", "계속 누르면 설정 초기화"},
    {"The pedal doesn't respond", "페달 응답 없음"},
    {"Connected to WiFi", "WiFi 연결 완료"},
    {"Scene saved", "Scene 저장 완료"},
    {"Scene not saved", "Scene 저장 실패"},
    {"Hold to save the current tone here", "길게 누르면 현재 톤 저장"},
    {"Volume is already at its maximum", "Volume 최대"},
    {"Tone restored", "톤 복구 완료"},
    {"Nothing to restore", "복구할 톤 없음"},
    {"Back Up All Tones", "전체 톤 백업"},
    {"Restore from Backup", "백업에서 복원"},
    {"Back up all tones?", "전체 톤을 백업할까요?"},
    {"Saves the knobs and effects of all 20 presets.\nTone models are left out, the previous backup is replaced.",
     "프리셋 20개의 노브와 이펙트를 저장합니다.\nTone Model은 제외되고, 이전 백업은 교체됩니다."},
    {"Back Up", "백업"},
    {"Restore this preset?", "이 프리셋을 복원할까요?"},
    {"Changes the knobs and effects of this preset to those of the backup.", "노브와 이펙트가 백업 값으로 변경됩니다."},
    {"Restore", "복원"},
    {"No backup yet", "백업 없음"},
    {"Reading the tones...", "톤 읽는 중..."},
    {"Tones backed up", "톤 백업 완료"},
    {"Tones loaded from the file", "톤 파일 복원 완료"},
    {"Tones not backed up", "톤 백업 실패"},
    {"Reset failed", "초기화 실패"},
    {"Restarted: the voltage was too low", "전압 부족으로 재시작됨"},
    {"Restarted after an error", "오류로 재시작됨"},

    // tones that differ
    {"The tone of this preset is different", "톤 불일치"},
    {"It was changed without this controller.", "컨트롤러 없이 변경된 프리셋입니다. 사용할 톤을 선택하세요."},
    {"Pedal Tone", "페달 톤"},
    {"Controller Tone", "컨트롤러 톤"},
    {"Pedal Tone, Update Scenes Too", "페달 톤 + Scene 반영"},
    {"Later", "나중에"},
    {"Another preset is here now", "다른 프리셋으로 교체됨"},
    {"Its scenes were saved for the preset before.\nClear them?", "저장된 Scene은 이전 프리셋의 것입니다.\n삭제할까요?"},
    {"Keep Scenes", "유지"},
    {"Clear Scenes", "Scene 삭제"},
    {"If Tones Differ", "톤 불일치 시"},
    {"When the tones are different", "톤 불일치 시"},
    {"For presets that were changed without this controller.\nWhich tone do you want to use?",
     "컨트롤러 없이 변경된 프리셋에\n사용할 톤을 선택하세요."},
    {"Ask", "매번 확인"},
    {"The backup is of another preset", "다른 프리셋의 백업입니다"},
    {"The backup is of this preset, that was here before.", "백업 당시 이 번호의 프리셋입니다."},
    {"Restore Anyway", "복원 진행"}
};

const char* ui_text(const char* english)
{
    if (ui_language_is_english())
    {
        return english;
    }

    for (size_t index = 0; index < sizeof(Translations) / sizeof(Translations[0]); index++)
    {
        if (strcmp(english, Translations[index].english) == 0)
        {
            return Translations[index].korean;
        }
    }

    return english;
}

void display_korean_init(void)
{
    lv_textarea_set_placeholder_text(objects.ui_preset_details_text_area, ui_text("Preset Description..."));
    lv_obj_set_style_text_font(objects.ui_preset_details_text_area, &ui_font_korean_24, LV_PART_TEXTAREA_PLACEHOLDER);
}
