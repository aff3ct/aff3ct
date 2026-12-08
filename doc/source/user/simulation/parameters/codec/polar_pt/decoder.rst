.. _dec-polar_pt-decoder-parameters:

Pre-transformed Polar Decoder parameters
----------------------------------------

.. _dec-polar_pt-dec-type:

``--dec-type, -D``
""""""""""""""""""

   :Type: text
   :Allowed values: ``SCL``
   :Default: ``SCL``
   :Examples: ``--dec-type SCL``

|factory::Decoder::p+type,D|

Description of the allowed values:

+--------------+---------------------------------------------------------------+
| Value        | Description                                                   |
+==============+===============================================================+
| ``SCL``      | Select the |SCL| algorithm, the dynamic frozen bits being     |
|              | computed along each path.                                     |
+--------------+---------------------------------------------------------------+

.. warning:: The ``SC``, ``SCF``, ``CHASE`` and ``ML`` values are accepted by
   the command line but only the ``SCL`` decoder is implemented.

.. _dec-polar_pt-dec-implem:

``--dec-implem``
""""""""""""""""

   :Type: text
   :Allowed values: ``NAIVE``
   :Default: ``NAIVE``
   :Examples: ``--dec-implem NAIVE``

|factory::Decoder::p+implem|

Description of the allowed values:

+-----------+--------------------------+
| Value     | Description              |
+===========+==========================+
| ``NAIVE`` | |dec-implem_descr_naive| |
+-----------+--------------------------+

.. |dec-implem_descr_naive| replace:: Select the naive implementation which is
   typically slow.

.. _dec-polar_pt-dec-lists:

``--dec-lists, -L``
"""""""""""""""""""

   :Type: integer
   :Default: ``8``
   :Examples: ``--dec-lists 128``

|factory::Decoder_polar_PT::p+lists,L|
