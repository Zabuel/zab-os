import re

ABOUT = 'アプリ：メトロノームを開いて。ラジオをつけて。'
APPS = [('Web Radio', r'(?:web|ウェブ)?ラジオ', 'ラジオ'), ('Music Player', r'音楽プレーヤー|音楽|ミュージック', '音楽プレーヤー'),
        ('Voice Memo', r'ボイスメモ|録音', 'ボイスメモ'), ('Sound Meter', r'騒音計', '騒音計'), ('Morse', r'モールス(?:信号)?', 'モールス'),
        ('Sound Box', r'サウンドボックス|効果音', 'サウンドボックス'), ('Guitar Tuner', r'(?:ギター)?チューナー', 'チューナー'),
        ('Metronome', r'メトロノーム', 'メトロノーム'), ('Relax', r'リラックス', 'リラックス'),
        ('Car Travel', r'ドライブ|車の旅', 'ドライブ'), ('Keyboard', r'キーボード', 'キーボード'),
        ('Air Mouse', r'(?:エア)?マウス', 'マウス'), ('ShortCut', r'ショートカット', 'ショートカット'),
        ('Gamepad', r'ゲームパッド', 'ゲームパッド'), ('Spirit Level', r'水準器', '水準器'),
        ('TV Remote', r'(?:テレビの?)?リモコン', 'リモコン'), ('QR Code', r'qr(?:コード)?', 'QRコード'),
        ('Notepad', r'メモ帳', 'メモ帳'), ('Calculator', r'電卓|計算機', '電卓'), ('Converter', r'単位変換|コンバーター', '単位変換'),
        ('Dice', r'サイコロ(?:アプリ)?', 'サイコロ'), ('Alarm', r'アラーム|目覚まし(?:時計)?', 'アラーム'),
        ('Countdown', r'タイマー|カウントダウン', 'タイマー'), ('Stopwatch', r'ストップウォッチ', 'ストップウォッチ'),
        ('Pomodoro', r'ポモドー?ロ', 'ポモドーロ'), ('World Clock', r'世界時計', '世界時計'), ('Days Left', r'残り日数', '残り日数'),
        ('Calendar', r'カレンダー', 'カレンダー'), ('Wi-Fi Setup', r'wi-?fiの?設定', 'WiFi設定'),
        ('Wi-Fi Transfer', r'(?:wi-?fi)?ファイル転送', 'ファイル転送'), ('USB Drive', r'usbドライブ|usbメモリ', 'USBドライブ'),
        ('Charge', r'充電(?:モード)?', '充電モード'), ('PassBomb', r'爆弾(?:ゲーム|回し)?', '爆弾ゲーム'),
        ('Marble Maze', r'迷路', '迷路'), ('Tightrope', r'綱渡り', '綱渡り'), ('Brick Breaker', r'ブロック崩し', 'ブロック崩し'),
        ('Echo', r'エコー(?:ゲーム)?|サイモン', 'エコーゲーム'), ('Vocalize', r'発声練習|歌ゲーム', '発声練習'),
        ('Reflex Duel', r'反射神経(?:ゲーム|対決)?', '反射神経対決'), ('Word Rain', r'ワードレイン|言葉の雨', 'ワードレイン'),
        ('Moo Box', r'牛の鳴き声(?:ボックス)?|モーボックス', '牛の鳴き声ボックス'), ('Fireworks', r'花火', '花火'),
        ('Weather', r'天気(?:アプリ|予報)', '天気予報')]
STRICT = {'Dice', 'Pomodoro'}


def command(text, said):
    found = re.search(rf"^(?:{said})(?P<app>の?アプリ)?を?(?P<verb>開いて|ひらいて|開けて|起動して|立ち上げて|見せて|表示して|"
                      rf"つけて|かけて|流して|始めて)(?:ね|よ)?(?:ください|くれる)?[!?]*$", text)
    if found:
        verb = found['verb']
        return verb in ('開いて', 'ひらいて', '開けて', '見せて', '表示して'), verb in ('つけて', 'かけて', '流して'), bool(found['app'])


def opening(answer):
    return f'{answer}を開きます。'
