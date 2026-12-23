# Copyright 2026 Timothy Place
"""Refresh this sketch's Python notebooks without a Jupyter server."""
import base64
import contextlib
import io
import json
from pathlib import Path

import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt


def refresh(path):
    book = json.loads(path.read_text())
    scope = {}
    count = 0
    for cell in book['cells']:
        if cell['cell_type'] != 'code':
            continue
        count += 1
        stream = io.StringIO()
        with contextlib.redirect_stdout(stream):
            exec(''.join(cell['source']), scope)
        outputs = []
        if stream.getvalue():
            outputs.append(dict(output_type='stream', name='stdout', text=stream.getvalue()))
        for num in plt.get_fignums():
            image = io.BytesIO()
            plt.figure(num).savefig(image, format='png', bbox_inches='tight')
            encoded = base64.b64encode(image.getvalue()).decode()
            outputs.append(dict(output_type='display_data', metadata={}, data={'image/png':encoded}))
        plt.close('all')
        cell.update(execution_count=count, outputs=outputs)
    path.write_text(json.dumps(book, indent=1)+'\n')


if __name__ == '__main__':
    for name in ('receive','speakers','cortex-m0'):
        refresh(Path(name+'.ipynb'))
    refresh(Path('decision.ipynb'))
