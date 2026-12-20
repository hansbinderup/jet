.. _jet_micro_sample:

micro-jet
#########

Loads Jet rules as text and evaluates them on the device:

* a fan rule in a fixed, static buffer: for one rule on a small device,
* a shipping rule and a bill-splitting rule from a ``k_heap``: for many rules, or
  rules that are replaced over the air. They give their memory back when they go.

Build and run it on ``native_sim``:

.. code-block:: console

   west build -b native_sim modules/lib/jet/zephyr/samples/micro-jet
   west build -t run

Expected output::

   fan at 18.5 C: 0
   fan at 27.0 C: 2
   fan at 31.5 C: 3
   shipping: {"fee":39,"total":271}
   split: {"share":25}
   pool: 0 bytes in use
