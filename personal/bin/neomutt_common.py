"""Load shared mailbox definitions and a private machine/identity profile."""
import json
import os
from pathlib import Path


def config_dir():
    return Path(os.environ.get('NEOMUTT_CONFIG_DIR', Path.home() / '.config/neomutt')).expanduser()


def load_profile():
    path = config_dir() / 'local.json'
    profile = json.loads(path.read_text())
    for key in ('root', 'bin_dir', 'real_binary', 'header_cache', 'lei_sync_db'):
        value = profile[key]
        profile[key] = str(Path(os.path.expandvars(value)).expanduser())
        if value.endswith('/') and not profile[key].endswith('/'):
            profile[key] += '/'
    return profile


def load_config():
    profile = load_profile()
    config = json.loads((config_dir() / 'lei-mailboxes.json').read_text())
    config.update(profile)
    for spec in config['mailboxes'].values():
        spec['query'] = spec['query'].replace('{email}', profile['email'])
    return config
