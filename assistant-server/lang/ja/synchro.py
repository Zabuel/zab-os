import re

ABOUT = 'Googleカレンダー：Googleカレンダーを同期して。'
ASKS = re.compile(r"(?:google|グーグル|カレンダー).*(?:同期|取り込|読み込|更新)", re.I)
NOTE = re.compile(r"メモして|覚えて|思い出させて")
GOING = 'Googleの予定を取りに行きます。'
ERRORS = {'address': 'カレンダーのアドレスが届いていません。パソコンに貼り付けて、もう一度頼んでください。',
          'refused': 'Googleがそのアドレスを受け付けません。もう一度頼んで、新しいアドレスを貼り付けてください。',
          'internet': 'Googleカレンダーを読めません。',
          'library': 'パソコンにライブラリが足りません。install.batをもう一度実行してください。',
          'card': 'カードにカレンダーを書き込めませんでした。',
          'pc': '予定を全部は受け取れませんでした。'}
ADDRESS = 'パソコンにウィンドウを開きました。カレンダーの秘密のアドレスを貼り付けて、保存してください。'


def received(count):
    return f'{count}件の予定を受け取りました。カレンダーに保存します。'


def done(shown, left):
    more = f'先の予定{left}件は入りきりませんでした。' if left else ''
    return f'同期しました。Googleの予定{shown}件がカレンダーアプリで見られます。{more}'
