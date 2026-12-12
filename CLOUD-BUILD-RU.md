# Сборка Windows без установки компилятора
1. Создай пустой репозиторий на https://github.com/new (можно private).
2. Распакуй этот архив. Загрузи содержимое в корень репозитория, включая Source и .github/workflows/build.yml. Если браузер пропустил скрытую папку .github, создай файл вручную через Add file → Create new file, указав имя .github/workflows/build.yml и скопировав содержимое из архива.
3. Открой Actions → Build Windows VST3. Сборка запускается при загрузке файлов; также можно нажать Run workflow. Если Actions отключены, сначала включи их.
4. После успешной сборки открой запуск, скачай Artifacts → PromptMIDI-Windows-x64. Распакуй внешний архив, затем внутренний PromptMIDI-Windows-x64.zip.
5. Скопируй всю папку Prompt MIDI.vst3 в C:\Program Files\Common Files\VST3 и пересканируй плагины в DAW.

Сборка не была запущена или проверена автором архива. GitHub Actions может потребовать доступную квоту. Ключ Gemini в репозиторий не добавляй: введи его в интерфейсе плагина.
