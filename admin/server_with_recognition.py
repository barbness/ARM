import socket
import sqlite3
import json
import os
import base64
import tempfile
import traceback
from pathlib import Path
from urllib.parse import urlparse, parse_qs
from email.parser import BytesParser
from email.policy import default as email_default_policy
from difflib import SequenceMatcher

import os
os.environ["PATH"] = "C:\\ffmpeg\\bin;" + os.environ.get("PATH", "")

import subprocess
try:
    result = subprocess.run(["ffmpeg", "-version"], capture_output=True, text=True)
    print("[FFMPEG] Найден:", result.stdout.splitlines()[0] if result.returncode == 0 else "Ошибка")
except Exception as e:
    print(f"[FFMPEG] Не найден: {e}")

print("сервер: " + __file__)

try:
    import wave
    from vosk import Model, KaldiRecognizer
    VOSK_AVAILABLE = True
    print("[DEBUG] Vosk импортирован успешно")
except ImportError as e:
    VOSK_AVAILABLE = False
    print(f"[WARNING] Vosk не установлен: {e}")

# Конфигурация сервера
HOST = "0.0.0.0"
PORT = 2000

BASE_DIR = Path(__file__).resolve().parent
DB_PATH = str(BASE_DIR / "data.db")
UPLOAD_DIR = BASE_DIR / "uploaded_homework_audio"

VOSK_MODEL_PATH = "C:/vosk-model-small-ru-0.22"
VOSK_MODEL = None

from pydub import AudioSegment
def convert_to_wav(input_path, output_path):
    """Конвертирует любой аудиоформат в WAV 16kHz mono 16-bit"""
    try:
        print(f"[CONVERT] Конвертация: {input_path} -> {output_path}")
        
        # Загружаем аудио (поддерживает MP3, OGG, M4A, и т.д.)
        audio = AudioSegment.from_file(str(input_path))
        
        # Конвертируем в нужный формат
        audio = audio.set_frame_rate(16000)  # 16 kHz
        audio = audio.set_channels(1)         # Моно
        audio = audio.set_sample_width(2)     # 16-bit
        
        # Сохраняем как WAV
        audio.export(str(output_path), format="wav")
        
        print(f"[CONVERT] Конвертация успешна")
        return True
    except Exception as e:
        print(f"[CONVERT] Ошибка конвертации: {e}")
        return False
def recognize_audio(audio_path):
    global VOSK_MODEL
    
    if VOSK_MODEL is None:
        print("[RECOGNIZE] Модель не загружена")
        return ""
    
    # Создаём временный WAV файл
    temp_wav = Path(tempfile.mktemp(suffix='.wav', dir=str(UPLOAD_DIR)))
    
    try:
        # Конвертируем аудио в WAV
        if not convert_to_wav(audio_path, temp_wav):
            print("[RECOGNIZE] Не удалось конвертировать аудио")
            return ""
        
        # Проверяем, что файл существует и не пустой
        if not temp_wav.exists() or temp_wav.stat().st_size == 0:
            print("[RECOGNIZE] Временный WAV файл пуст")
            return ""
        
        # Открываем WAV файл для распознавания
        wf = wave.open(str(temp_wav), "rb")
        
        sample_rate = wf.getframerate()
        channels = wf.getnchannels()
        sample_width = wf.getsampwidth()
        
        print(f"[RECOGNIZE] Параметры аудио: {sample_rate} Гц, {channels} канал(ов), {sample_width * 8} бит")
        
        # Создаём распознаватель
        rec = KaldiRecognizer(VOSK_MODEL, sample_rate)
        rec.SetWords(False)
        
        recognized_parts = []
        
        # Читаем и распознаём по частям
        while True:
            data = wf.readframes(4000)
            if len(data) == 0:
                break
            if rec.AcceptWaveform(data):
                result = json.loads(rec.Result())
                text = result.get("text", "").strip()
                if text:
                    recognized_parts.append(text)
        
        # Финальный результат
        final_result = json.loads(rec.FinalResult())
        final_text = final_result.get("text", "").strip()
        if final_text:
            recognized_parts.append(final_text)
        
        wf.close()
        
        recognized_text = " ".join(recognized_parts).strip()
        
        if recognized_text:
            print(f"[RECOGNIZE] Распознано: '{recognized_text}'")
        else:
            print("[RECOGNIZE] Речь не распознана (тишина или неразборчиво)")
        
        return recognized_text
        
    except wave.Error as e:
        print(f"[RECOGNIZE] WAV ошибка: {e}")
        return ""
    except Exception as e:
        print(f"[RECOGNIZE] Ошибка: {type(e).__name__}: {e}")
        return ""
    finally:
        # Удаляем временный файл
        if temp_wav.exists():
            try:
                temp_wav.unlink()
            except:
                pass
def init_vosk():
    """Загружает Vosk модель из C:\vosk-model-small-ru-0.22"""
    global VOSK_MODEL, VOSK_AVAILABLE
    
    if not VOSK_AVAILABLE:
        print("[VOSK] Vosk не установлен, распознавание речи недоступно")
        return False
    
    model_path = Path(VOSK_MODEL_PATH)
    
    if not model_path.exists():
        print(f"[VOSK] Модель НЕ найдена в: {model_path}")
        return False
    
    # Проверяем наличие папки am (в ней лежит final.mdl)
    am_dir = model_path / "am"
    if not am_dir.exists():
        print(f"[VOSK] Папка 'am' не найдена в {model_path}")
        return False
    
    # Проверяем наличие файла final.mdl
    final_mdl = am_dir / "final.mdl"
    if not final_mdl.exists():
        print(f"[VOSK] Файл final.mdl не найден в {am_dir}")
        return False
    
    try:
        print(f"[VOSK] Загрузка модели из: {model_path}")
        print(f"[VOSK] Найден файл: {final_mdl}")
        VOSK_MODEL = Model(str(model_path))
        print("[VOSK] Модель загружена успешно!")
        return True
    except Exception as e:
        print(f"[VOSK] Ошибка загрузки модели: {e}")
        traceback.print_exc()
        VOSK_MODEL = None
        return False

def json_response(data):
    return json.dumps(data, ensure_ascii=False)
def error_response(message, error_type="server_error", status="error"):
    return json_response({
        "status": status,
        "error": message,
        "error_type": error_type,
    })

def init_database():
    """Создаёт таблицы в серверной data.db"""
    conn = sqlite3.connect(DB_PATH)
    cursor = conn.cursor()

    try:
        cursor.execute("PRAGMA foreign_keys = ON")

        cursor.execute("""
            CREATE TABLE IF NOT EXISTS users (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                login TEXT NOT NULL UNIQUE,
                password_hash TEXT NOT NULL
            )
        """)

        cursor.execute("""
            CREATE TABLE IF NOT EXISTS schedule (
                day INTEGER,
                month INTEGER,
                year INTEGER,
                schedule TEXT,
                PRIMARY KEY (day, month, year)
            )
        """)

        cursor.execute("""
            CREATE TABLE IF NOT EXISTS schedule_requests (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                login TEXT NOT NULL,
                request_date TEXT NOT NULL,
                time TEXT NOT NULL,
                status TEXT NOT NULL DEFAULT 'pending',
                created_at TEXT DEFAULT CURRENT_TIMESTAMP
            )
        """)

        cursor.execute("""
            CREATE TABLE IF NOT EXISTS image_files (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                file_name TEXT NOT NULL,
                mime_type TEXT NOT NULL,
                image_data TEXT NOT NULL,
                homework_type TEXT,
                homework_subtype TEXT,
                reference_text TEXT,
                target_sound TEXT,
                instruction_text TEXT,
                created_at TEXT DEFAULT CURRENT_TIMESTAMP
            )
        """)

        cursor.execute("""
            CREATE TABLE IF NOT EXISTS user_image_files (
                user_id INTEGER NOT NULL,
                image_id INTEGER NOT NULL,
                attached_at TEXT DEFAULT CURRENT_TIMESTAMP,
                PRIMARY KEY (user_id, image_id),
                FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE,
                FOREIGN KEY (image_id) REFERENCES image_files(id) ON DELETE CASCADE
            )
        """)

        cursor.execute("""
            CREATE TABLE IF NOT EXISTS user_homework_types (
                user_id INTEGER NOT NULL,
                homework_type TEXT NOT NULL,
                attached_at TEXT DEFAULT CURRENT_TIMESTAMP,
                PRIMARY KEY (user_id, homework_type),
                FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
            )
        """)

        cursor.execute("""
            CREATE TABLE IF NOT EXISTS homework_attempts (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                user_id INTEGER NOT NULL,
                image_id INTEGER NOT NULL,
                audio_path TEXT,
                reference_text TEXT,
                recognized_text TEXT,
                result TEXT,
                score REAL,
                audio_quality_status TEXT,
                audio_quality_message TEXT,
                feedback TEXT,
                server_json TEXT,
                created_at TEXT DEFAULT CURRENT_TIMESTAMP,
                FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE,
                FOREIGN KEY (image_id) REFERENCES image_files(id) ON DELETE CASCADE
            )
        """)

        cursor.execute("""
            CREATE TABLE IF NOT EXISTS user_forms (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                user_id INTEGER NOT NULL,
                child_full_name TEXT NOT NULL,
                child_birth_date TEXT NOT NULL,
                child_weight TEXT,
                child_height TEXT,
                parent_full_name TEXT NOT NULL,
                reason TEXT NOT NULL,
                family_anamnesis TEXT,
                what_pregnansy TEXT,
                sick_while_pregnansy TEXT,
                displacement_of_the_cervical_vertebrae TEXT,
                diagnosis_after_birth TEXT,
                agpar INTEGER,
                quality_sleep_appetite TEXT,
                covid TEXT,
                age_of_sosaniya TEXT,
                somatic_illnesses TEXT,
                brain_injuries TEXT,
                poperhivaniya TEXT,
                crawling TEXT,
                spec_massage TEXT,
                age_of_sitting TEXT,
                age_of_walking TEXT,
                brightness_of_syllables TEXT,
                age_of_babbling TEXT,
                age_of_phrase TEXT,
                vaccinations TEXT,
                malaise_and_cramps TEXT,
                words_syllables_for_now TEXT,
                asks TEXT,
                main_hand TEXT,
                new_places_behaviour TEXT,
                family_talking TEXT,
                peculiarities TEXT,
                specialists TEXT,
                technologies TEXT,
                bicycle_riding TEXT,
                roller_coaster TEXT,
                fav_games TEXT,
                play_alone_or_in_company TEXT,
                jumping TEXT,
                problem_with_dressing TEXT,
                self_service TEXT,
                food_chosing TEXT,
                how_sleeps TEXT,
                instinct_of_self_preservation TEXT,
                created_at TEXT DEFAULT CURRENT_TIMESTAMP,
                FOREIGN KEY (user_id) REFERENCES users(id) ON DELETE CASCADE
            )
        """)

        cursor.execute("""
            CREATE TABLE IF NOT EXISTS form_multiple_answers (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                form_id INTEGER NOT NULL,
                question_key TEXT NOT NULL,
                answer_text TEXT NOT NULL,
                FOREIGN KEY (form_id) REFERENCES user_forms(id) ON DELETE CASCADE
            )
        """)

        conn.commit()
        print(f"[DB] База данных инициализирована: {DB_PATH}")

    except Exception as e:
        print(f"[DB ERROR] {e}")
        traceback.print_exc()
    finally:
        cursor.close()
        conn.close()
def serialize_sqlite_value(value):
    if isinstance(value, bytes):
        return base64.b64encode(value).decode("ascii")
    return value

def recv_http_request(client_socket):
    """Читает весь HTTP-запрос, включая тело по Content-Length."""
    raw = b""

    while b"\r\n\r\n" not in raw:
        chunk = client_socket.recv(4096)
        if not chunk:
            break
        raw += chunk

    if b"\r\n\r\n" not in raw:
        return raw

    header_bytes, body = raw.split(b"\r\n\r\n", 1)
    headers_text = header_bytes.decode("iso-8859-1", errors="replace")

    content_length = 0
    for line in headers_text.split("\r\n")[1:]:
        if line.lower().startswith("content-length:"):
            try:
                content_length = int(line.split(":", 1)[1].strip())
            except ValueError:
                content_length = 0
            break

    while len(body) < content_length:
        chunk = client_socket.recv(4096)
        if not chunk:
            break
        body += chunk

    return header_bytes + b"\r\n\r\n" + body
class HttpRequest:
    def __init__(self, method, path, headers, body):
        self.method = method
        self.path = path
        self.headers = headers
        self.body = body
def parse_http_request(raw_request):
    if not raw_request:
        return HttpRequest("", "", {}, b"")

    if b"\r\n\r\n" in raw_request:
        header_bytes, body = raw_request.split(b"\r\n\r\n", 1)
    else:
        header_bytes, body = raw_request, b""

    header_text = header_bytes.decode("iso-8859-1", errors="replace")
    lines = header_text.split("\r\n")

    if not lines or not lines[0].strip():
        return HttpRequest("", "", {}, body)

    request_line_parts = lines[0].split(" ")
    method = request_line_parts[0] if len(request_line_parts) > 0 else ""
    path = request_line_parts[1] if len(request_line_parts) > 1 else ""

    headers = {}
    for line in lines[1:]:
        if ":" in line:
            key, value = line.split(":", 1)
            headers[key.strip().lower()] = value.strip()

    return HttpRequest(method, path, headers, body)

def handle_database_request(path):
    if path == "":
        print("____Server is normal____\n\n")
        return "1"

    if path.startswith("/get_data"):
        return handle_get_data(path)

    if path.startswith("/post_data"):
        return handle_post_data(path)

    if path.startswith("/delete_data"):
        return handle_delete_data(path)

    if path.startswith("/update_data"):
        return handle_update_data(path)

    return error_response("Unknown endpoint", "unknown_endpoint")
def handle_get_data(path):
    parsed = urlparse(path)
    params = parse_qs(parsed.query)

    table = params.get("table", [None])[0]
    select = params.get("selectParam", ["*"])[0]
    filter_condition = params.get("filter", [""])[0]

    conn = None
    cursor = None

    try:
        if not table:
            return error_response("Не передан параметр table", "missing_table")

        conn = sqlite3.connect(DB_PATH)
        cursor = conn.cursor()

        if filter_condition.strip():
            query = f"SELECT {select} FROM {table} WHERE {filter_condition}"
        else:
            query = f"SELECT {select} FROM {table}"

        print(f"[DEBUG] SQL: {query}")
        cursor.execute(query)

        rows = [
            [serialize_sqlite_value(value) for value in row]
            for row in cursor.fetchall()
        ]

        print("[DATA] " + json.dumps(rows, ensure_ascii=False))
        return json.dumps(rows, ensure_ascii=False)

    except Exception as e:
        print(f"[ERROR] {type(e).__name__}: {e}")
        traceback.print_exc()
        return error_response(str(e), type(e).__name__)

    finally:
        if cursor:
            cursor.close()
        if conn:
            conn.close()
def handle_post_data(path):
    parsed = urlparse(path)
    params = parse_qs(parsed.query)

    table = params.get("table", [None])[0]
    insertparam = params.get("insertparam", [""])[0]
    values = params.get("values", [""])[0]

    conn = sqlite3.connect(DB_PATH)
    cursor = conn.cursor()

    try:
        if not table:
            return error_response("Не передан параметр table", "missing_table")

        if not insertparam:
            return error_response("Не передан параметр insertparam", "missing_insertparam")

        query = f"INSERT INTO {table} ({insertparam}) VALUES ({values})"
        print(f"[DEBUG] SQL: {query}")

        cursor.execute(query)
        last_id = cursor.lastrowid
        conn.commit()

        return json_response({"status": "success", "last_id": last_id})

    except Exception as e:
        if conn:
            conn.rollback()

        print(f"[ERROR] {type(e).__name__}: {str(e)}")
        traceback.print_exc()

        return error_response(str(e), type(e).__name__)

    finally:
        if cursor:
            cursor.close()
        if conn:
            conn.close()
def handle_delete_data(path):
    parsed = urlparse(path)
    params = parse_qs(parsed.query)

    table = params.get("table", [None])[0]
    filter_condition = params.get("filter", [""])[0]

    conn = sqlite3.connect(DB_PATH)
    cursor = conn.cursor()

    try:
        query = f"DELETE FROM {table} WHERE {filter_condition}"
        print(f"[DEBUG] SQL: {query}")

        cursor.execute(query)
        conn.commit()

        return json_response({"status": "success"})

    except Exception as e:
        if conn:
            conn.rollback()

        print(f"[ERROR] {type(e).__name__}: {str(e)}")
        traceback.print_exc()

        return error_response(str(e), type(e).__name__)

    finally:
        if cursor:
            cursor.close()
        if conn:
            conn.close()
def handle_update_data(path):
    parsed = urlparse(path)
    params = parse_qs(parsed.query)

    table = params.get("table", [None])[0]
    set_param = params.get("setParam", [""])[0]
    filter_condition = params.get("filter", [""])[0]

    conn = sqlite3.connect(DB_PATH)
    cursor = conn.cursor()

    try:
        query = f"UPDATE {table} SET {set_param} WHERE {filter_condition}"
        print(f"[DEBUG] SQL: {query}")

        cursor.execute(query)
        conn.commit()

        return json_response({"status": "success"})

    except Exception as e:
        if conn:
            conn.rollback()

        print(f"[ERROR] {type(e).__name__}: {str(e)}")
        traceback.print_exc()

        return error_response(str(e), type(e).__name__)

    finally:
        if cursor:
            cursor.close()
        if conn:
            conn.close()

def handle_evaluate_homework(request):
    """Endpoint для проверки домашнего задания с использованием Vosk"""
    try:
        form = parse_multipart_form(request)

        fields = form["fields"]
        files = form["files"]

        audio_info = files.get("audio_file")
        if audio_info is None:
            return error_response("Не передан audio_file", "missing_audio_file")

        login = fields.get("login", "")
        image_id = int(fields.get("image_id", "-1"))
        homework_type = fields.get("homework_type", "")
        homework_subtype = fields.get("homework_subtype", "")
        reference_text = fields.get("reference_text", "")
        target_sound = fields.get("target_sound", "")

        audio_quality_status = fields.get("audio_quality_status", "ok")
        audio_quality_message = fields.get("audio_quality_message", "")

        if not reference_text.strip():
            return error_response("Не передан reference_text", "missing_reference_text")

        audio_path = save_uploaded_audio(audio_info)

        # Распознаём речь с помощью Vosk
        recognized_text = recognize_audio(audio_path)
        
        # Если Vosk не распознал, пробуем recognized_text_debug
        if not recognized_text:
            recognized_text = fields.get("recognized_text_debug", "").strip()

        score = compare_text(reference_text, recognized_text)
        result, feedback = build_feedback(score, reference_text, recognized_text, target_sound)

        response_data = {
            "status": "ok",
            "image_id": image_id,
            "login": login,
            "homework_type": homework_type,
            "homework_subtype": homework_subtype,
            "reference_text": reference_text,
            "recognized_text": recognized_text,
            "target_sound": target_sound,
            "audio_path": str(audio_path),
            "audio_quality_status": audio_quality_status,
            "audio_quality_message": audio_quality_message,
            "result": result,
            "score": score,
            "feedback": feedback,
        }
        
        print(f"[RESPONSE] Оценка: {score}, Результат: {result}")
        if recognized_text:
            print(f"[RESPONSE] Распознано: {recognized_text}")
        
        return json_response(response_data)

    except Exception as e:
        print(f"[ERROR] evaluate/homework: {type(e).__name__}: {e}")
        traceback.print_exc()
        return error_response(str(e), type(e).__name__)
def parse_multipart_form(request):
    content_type = request.headers.get("content-type", "")

    if "multipart/form-data" not in content_type:
        raise ValueError("Ожидался multipart/form-data")

    message_bytes = (
        f"Content-Type: {content_type}\r\n"
        "MIME-Version: 1.0\r\n"
        "\r\n"
    ).encode("utf-8") + request.body

    message = BytesParser(policy=email_default_policy).parsebytes(message_bytes)

    fields = {}
    files = {}

    for part in message.iter_parts():
        disposition = part.get("Content-Disposition", "")
        if "form-data" not in disposition:
            continue

        name = part.get_param("name", header="content-disposition")
        filename = part.get_param("filename", header="content-disposition")

        if not name:
            continue

        payload = part.get_payload(decode=True) or b""

        if filename:
            files[name] = {
                "filename": filename,
                "content_type": part.get_content_type(),
                "data": payload,
            }
        else:
            fields[name] = payload.decode("utf-8", errors="replace")

    return {"fields": fields, "files": files}
def save_uploaded_audio(audio_info):
    UPLOAD_DIR.mkdir(parents=True, exist_ok=True)

    original_name = audio_info.get("filename") or "audio.wav"
    suffix = Path(original_name).suffix or ".wav"

    with tempfile.NamedTemporaryFile(
        delete=False,
        suffix=suffix,
        prefix="homework_",
        dir=str(UPLOAD_DIR),
    ) as temp_file:
        temp_file.write(audio_info["data"])
        return Path(temp_file.name)
def normalize_text(text):
    return (
        text.lower()
        .replace("ё", "е")
        .replace(".", "")
        .replace(",", "")
        .replace("!", "")
        .replace("?", "")
        .replace(":", "")
        .replace(";", "")
        .strip()
    )
def compare_text(reference_text, recognized_text):
    reference = normalize_text(reference_text)
    recognized = normalize_text(recognized_text)

    if not reference or not recognized:
        return 0.0

    return round(SequenceMatcher(None, reference, recognized).ratio(), 4)
def build_feedback(score, reference_text, recognized_text, target_sound):
    if not recognized_text.strip():
        return (
            "bad",
            "Речь не удалось распознать. Попробуйте записать ещё раз: ближе к микрофону и без шума."
        )

    if score >= 0.85:
        return (
            "ok",
            f"Отлично! Распознано: «{recognized_text}»"
        )

    if score >= 0.55:
        return (
            "suspicious",
            f"Похоже на правильный ответ. Ожидалось: «{reference_text}», распознано: «{recognized_text}»"
        )

    if target_sound.strip():
        return (
            "bad",
            f"Пока не засчитано. Ожидалось: «{reference_text}», распознано: «{recognized_text}». Обратите внимание на звук [{target_sound}]."
        )

    return (
        "bad",
        f"Пока не засчитано. Ожидалось: «{reference_text}», распознано: «{recognized_text}»."
    )

def handle_request(request):
    parsed_path = urlparse(request.path).path

    if parsed_path in ("", "/"):
        print("____Server is normal____\n\n")
        return "1"

    if parsed_path == "/evaluate/homework" and request.method.upper() == "POST":
        return handle_evaluate_homework(request)

    return handle_database_request(request.path)

def start_server():
    # Инициализируем базу данных
    init_database()
    
    # Инициализируем Vosk для распознавания речи
    if VOSK_AVAILABLE:
        init_vosk()
    else:
        print("[WARNING] Распознавание речи недоступно без Vosk")
        print("[WARNING] Установите Vosk: pip install vosk")

    server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    server.bind((HOST, PORT))
    server.listen(10)

    print("_____Server started_____\n\n")
    print(f"Listening on http://{HOST}:{PORT}")
    print(f"Database: {DB_PATH}")
    print(f"Upload directory: {UPLOAD_DIR}")
    print(f"Vosk model path: {VOSK_MODEL_PATH}")
    print(f"Vosk loaded: {VOSK_MODEL is not None}")

    try:
        while True:
            client_socket, address = server.accept()

            try:
                raw_request = recv_http_request(client_socket)
                request = parse_http_request(raw_request)

                print(f"Received: {request.method} {request.path} from {address}")

                response_data = handle_request(request)

                response_body = response_data.encode("UTF-8")
                http_response = (
                    "HTTP/1.1 200 OK\r\n"
                    "Content-Type: application/json; charset=utf-8\r\n"
                    f"Content-Length: {len(response_body)}\r\n"
                    "Connection: close\r\n"
                    "\r\n"
                ).encode("UTF-8") + response_body

                client_socket.sendall(http_response)

            except Exception as e:
                print(f"[ERROR] Ошибка обработки клиента: {type(e).__name__}: {e}")
                traceback.print_exc()

                response_body = error_response(str(e), type(e).__name__).encode("UTF-8")
                http_response = (
                    "HTTP/1.1 500 Internal Server Error\r\n"
                    "Content-Type: application/json; charset=utf-8\r\n"
                    f"Content-Length: {len(response_body)}\r\n"
                    "Connection: close\r\n"
                    "\r\n"
                ).encode("UTF-8") + response_body

                client_socket.sendall(http_response)

            finally:
                client_socket.close()

    except KeyboardInterrupt:
        print("\n____Server stopped by user____\n\n")

    finally:
        server.close()

if __name__ == "__main__":
    try:
        start_server()
    except Exception as e:
        print(f"[FATAL] {type(e).__name__}: {e}")
        traceback.print_exc()
        print("\n____Server crashed____\n\n")
        input("Нажмите Enter для выхода...")


